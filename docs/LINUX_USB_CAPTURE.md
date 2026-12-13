# Captura USB del HS5 en Linux

El objetivo es obtener trazas de referencia del SDK para investigar un backend
nativo. `usbmon` registra peticiones USB (URB), no todos los paquetes físicos.
Se han capturado trazas del HS5-530XM con este procedimiento, con la excepción
del directorio de salida descrita abajo. Esto no demuestra que podamos
reconstruir el protocolo ni que las trazas estén completas.

**Privacidad:** cada captura contiene tráfico de **todos los dispositivos del
bus USB elegido**, no solo del HS5: puede incluir datos de teclado, red,
almacenamiento, números de serie y muestras. Usa un bus dedicado si es posible;
no desconectes nada necesario para acceder a Linux. Guarda los archivos fuera
del repositorio, con permisos privados, y no los compartas ni hagas commit sin
revisarlos y decidir qué datos pueden divulgarse. Filtrar después no elimina
automáticamente datos sensibles de los paquetes conservados.

## Preparación

Conecta el HS5 al host Linux. La captura USB debe ejecutarse en el host que
controla físicamente el dispositivo; en una máquina virtual el tráfico y sus
permisos pueden ser distintos.

```bash
sudo apt update
sudo apt install usbutils tshark
sudo modprobe usbmon
lsusb -d 0e36:
sudo dumpcap -D
mkdir -p "$HOME/hs5-usb-traces"
chmod 700 "$HOME/hs5-usb-traces"
```

Busca el bus del HS5 en `lsusb` y su interfaz correspondiente en `dumpcap -D`.
Por ejemplo, `Bus 001` corresponde a `usbmon1` (**no** `usbmon0`, que reúne
todos los buses). El número de dispositivo puede cambiar al reconectarlo.
Los ejemplos siguientes usan `usbmon1`; cambia ese valor si el bus es otro.
No se cambia ningún permiso global de usbmon. `sudo` solo se utiliza para la
captura, y los programas del SDK se ejecutan como usuario normal.

Copia la versión actual de `examples/linux/hs5_sdk_probe.c` a `~/tiepie-sdk`
en Linux y recompílala junto al SDK extraído:

```bash
cd ~/tiepie-sdk
cc -std=c11 -Wall -Wextra -Wpedantic -I. hs5_sdk_probe.c -L. -ltiepie-hw -o hs5-sdk-probe
```

El modo normal abre el osciloscopio y `--list-only` no lo abre explícitamente,
aunque la inicialización y el descubrimiento del SDK pueden generar tráfico.
Para la prueba de bloque se necesita también el ejecutable `hs5-sdk-block` de
la [guía Linux](./LINUX_SETUP.md). Usa las mismas versiones y el mismo equipo
para todas las pruebas.

## Dos terminales SSH

Abre dos sesiones en Linux. En la primera, desde `~/tiepie-sdk`, inicia la
captura y espera a que `dumpcap` indique que está capturando:

```bash
sudo dumpcap -i usbmon1 -s 0 -a duration:60 -w "$HOME/hs5-usb-traces/01-listado.pcapng"
```

En la segunda, ejecuta inmediatamente:

```bash
cd ~/tiepie-sdk
LD_LIBRARY_PATH="$PWD" ./hs5-sdk-probe --list-only
echo "Resultado: $?"
```

Espera a que termine `dumpcap` y anota cuántos paquetes capturó y si informa
de pérdidas. No reutilices el mismo archivo: `dumpcap` puede sobrescribirlo.
Repite con nombres distintos y una sola operación en cada captura:

| Archivo de captura | Comando en la segunda sesión, desde `~/tiepie-sdk` |
|---|---|
| `02-apertura.pcapng` | `LD_LIBRARY_PATH="$PWD" ./hs5-sdk-probe` |
| `03-bloque.pcapng` | `LD_LIBRARY_PATH="$PWD" ./hs5-sdk-block NUMERO_DE_SERIE > bloque-usb.csv 2> bloque-usb.log` |

Para cada fila, cambia únicamente el nombre tras `-w` en el comando de
`dumpcap`, espera a que esté capturando y ejecuta el comando de la fila en la
otra sesión. A continuación ejecuta `echo "Resultado: $?"` para registrar el
resultado. Sustituye `NUMERO_DE_SERIE` por el que mostró el probe. No uses
`--awg`: estas pruebas no solicitan activarlo. Conserva el resultado de cada
comando, el log, las versiones de Linux y SDK, el bus y la dirección USB, el
estado de las conexiones y los avisos o pérdidas de `dumpcap`. Las operaciones
son acumulativas: el bloque también incluye descubrimiento, apertura,
configuración y cierre; restar dos trazas no identifica comandos por sí solo.

Cada `dumpcap` se detiene a los 60 segundos. Si no está listo antes de ejecutar
el comando, si el comando dura más, si hay pérdidas, errores o una reconexión,
repite con un archivo nuevo y registra la incidencia.

En una instalación, `sudo dumpcap` no pudo crear archivos en el directorio
privado del usuario, aunque sí funcionó en un directorio temporal privado
creado con `sudo mktemp -d /tmp/hs5-usb-XXXXXXXX`. La causa no está confirmada.
Si ocurre lo mismo, usa esa ruta como destino de `dumpcap` y, antes de
reiniciar, copia los archivos a un nuevo directorio privado del usuario con
`sudo install -m 600 -o "$(id -u)" -g "$(id -g)"`; comprueba que cada copia
existe. Los archivos temporales pueden desaparecer al reiniciar.

## Comprobación local

Los archivos creados con `sudo` pueden pertenecer a root. Para leerlos como tu
usuario, cambia únicamente la propiedad de estos tres archivos concretos:

```bash
sudo chown "$(id -un):$(id -gn)" "$HOME/hs5-usb-traces/01-listado.pcapng" "$HOME/hs5-usb-traces/02-apertura.pcapng" "$HOME/hs5-usb-traces/03-bloque.pcapng"
chmod 600 "$HOME/hs5-usb-traces/01-listado.pcapng" "$HOME/hs5-usb-traces/02-apertura.pcapng" "$HOME/hs5-usb-traces/03-bloque.pcapng"
```

Para comprobar que hay URB del HS5, sustituye `1` y `4` por los números
**actuales** de bus y dispositivo de `lsusb`, escritos en decimal:

```bash
tshark -r "$HOME/hs5-usb-traces/03-bloque.pcapng" \
  -Y 'usb.bus_id == 1 && usb.device_address == 4' \
  -T fields -e frame.number | wc -l
```

Repite la comprobación para los otros dos archivos. Un número mayor que cero
solo confirma que hay registros del dispositivo: no confirma ausencia de
pérdidas ni captura completa de cargas útiles. Si es cero, revisa bus,
dirección, momento de inicio, permisos y errores antes de continuar. El filtro
es de visualización posterior, no limita los datos guardados en el archivo.

## Experimentos aislados con marcadores

Estos experimentos se han ejecutado con el HS5-530XM. No necesitan conectar
CH1 al AWG: no abren el generador ni adquieren muestras. Las operaciones
`set-rate` y `set-range` **cambian la configuración y no la restauran**.
El cambio de frecuencia puede afectar a la longitud de registro, resolución
y trigger; el de rango en CH1 puede desactivar el autorango y afectar al
trigger. No los ejecutes si necesitas preservar los ajustes actuales.

Copia `examples/linux/hs5_sdk_experiment.c` y `examples/linux/hs5_marker.h` del repositorio al directorio
`~/tiepie-sdk` del host Linux. Por ejemplo, desde la raíz del repositorio en
el Mac, sustituyendo `USUARIO@HOST` por tu destino SSH habitual:

```bash
scp examples/linux/hs5_sdk_experiment.c examples/linux/hs5_marker.h USUARIO@HOST:~/tiepie-sdk/
```

En Linux, compílalo junto al SDK extraído:

```bash
cd ~/tiepie-sdk
cc -std=c11 -Wall -Wextra -Wpedantic -I. hs5_sdk_experiment.c -L. -ltiepie-hw -o hs5-sdk-experiment
```

En la primera terminal, comprueba el bus y dirección actuales; las capturas
siguientes usan `usbmon1` como ejemplo. Crea dos directorios privados nuevos:
uno temporal para `dumpcap` y otro para los resultados conservados.

```bash
lsusb -d 0e36:
sudo modprobe usbmon
mkdir -p "$HOME/hs5-usb-traces"
chmod 700 "$HOME/hs5-usb-traces"
umask 077
OUT_DIR=$(mktemp -d "$HOME/hs5-usb-traces/exp-XXXXXXXX")
TRACE_DIR=$(sudo mktemp -d /tmp/hs5-usb-XXXXXXXX)
printf 'Resultados: %s\nCapturas temporales: %s\n' "$OUT_DIR" "$TRACE_DIR"
```

En la segunda terminal, sustituye la ruta por la que se acaba de imprimir y
el número por el que mostró el probe. Ambas terminales deben permanecer en el
mismo host durante cada experimento.

```bash
cd ~/tiepie-sdk
umask 077
OUT_DIR="$HOME/hs5-usb-traces/exp-SUSTITUIR"
SERIAL=NUMERO_DE_SERIE
test -d "$OUT_DIR" && echo "Directorio encontrado"
```

Para cada fila de la tabla, en la primera terminal fija `NAME` al nombre
indicado y ejecuta el bloque siguiente. Espera al mensaje `Capturing on ...`
antes de ejecutar el comando de esa fila en la segunda terminal. Espera a que
termine la captura antes de pasar a la siguiente fila. No reutilices nombres:
`dumpcap` puede sobrescribir archivos. Ajusta `usbmon1` si corresponde.

```bash
NAME=get-rate
set -o pipefail
sudo dumpcap -i usbmon1 -s 0 -a duration:60 -w "$TRACE_DIR/$NAME.pcapng" 2>&1 | tee "$OUT_DIR/$NAME.dumpcap.log"
rc=$?
printf '%s\n' "$rc" > "$OUT_DIR/$NAME.dumpcap.exit"
sudo install -m 600 -o "$(id -u)" -g "$(id -g)" "$TRACE_DIR/$NAME.pcapng" "$OUT_DIR/$NAME.pcapng"
ls -l "$OUT_DIR/$NAME.pcapng"
```

En cada comando de la segunda terminal se guarda el log y, por separado, el
código de salida. Los valores elegidos para los setters son solicitudes: el
SDK puede ajustarlos y el log registra el valor efectivo.

| `NAME` | Comando en la segunda terminal |
|---|---|
| `get-rate` | `LD_LIBRARY_PATH="$PWD" ./hs5-sdk-experiment "$SERIAL" get-rate 2> "$OUT_DIR/get-rate.log"; rc=$?; echo "$rc" \| tee "$OUT_DIR/get-rate.exit"` |
| `set-rate` | `LD_LIBRARY_PATH="$PWD" ./hs5-sdk-experiment "$SERIAL" set-rate 500000 2> "$OUT_DIR/set-rate.log"; rc=$?; echo "$rc" \| tee "$OUT_DIR/set-rate.exit"` |
| `get-range` | `LD_LIBRARY_PATH="$PWD" ./hs5-sdk-experiment "$SERIAL" get-range 2> "$OUT_DIR/get-range.log"; rc=$?; echo "$rc" \| tee "$OUT_DIR/get-range.exit"` |
| `set-range` | `LD_LIBRARY_PATH="$PWD" ./hs5-sdk-experiment "$SERIAL" set-range 4 2> "$OUT_DIR/set-range.log"; rc=$?; echo "$rc" \| tee "$OUT_DIR/set-range.exit"` |

Si un comando devuelve un código distinto de cero, si `dumpcap` informa de
pérdidas o si la copia falla, conserva los logs y repite con una sesión nueva.
Anota bus, dirección, modelo, versión del SDK y cualquier reconexión. Copia al
Mac los archivos resultantes solo por un canal de confianza; mantenlos en
`hs5-usb-traces/`, que está ignorado por Git, sin publicarlos. Cada captura
incluye el tráfico de todo el bus y debe tratarse como privada. Las copias
temporales en `/tmp` pueden desaparecer al reiniciar.

En el Mac, desde la raíz del repositorio, usa los valores reales de bus,
dirección y ruta; repite para cada pareja de archivos:

```bash
python3 research/usb_trace_summary.py --bus 1 --device 8 \
  --window-log hs5-usb-traces/experimento/get-rate.log \
  hs5-usb-traces/experimento/get-rate.pcapng
```

Las marcas delimitan únicamente la duración de la llamada SDK usando el reloj
del host; una transferencia asíncrona puede ocurrir fuera de la ventana.
No prueban causalidad. Una ventana vacía no implica fallo si la captura completa
contiene registros del HS5. Revisa también los códigos de salida, el estado SDK
y los logs de `dumpcap`.

### Comparación del inicio de adquisición

Para comprobar si la configuración influye en el tráfico de una adquisición,
se han preparado tres capturas de bloque: 1 MHz, 500 kHz y otra vez 1 MHz.
Cambian los ajustes de medida y no restauran los anteriores. No abren el
generador ni requieren conexión con el AWG. Mantén constantes las conexiones y
evita otros programas que usen el instrumento. Las capturas USB y los CSV
contienen posibles datos sensibles. Este procedimiento se ha ejecutado con el
HS5-530XM; la interpretación del protocolo sigue abierta.

Copia desde el Mac los dos archivos actualizados y compila en Linux:

```bash
scp examples/linux/hs5_sdk_block.c examples/linux/hs5_marker.h USUARIO@HOST:~/tiepie-sdk/
```

```bash
cd ~/tiepie-sdk
cc -std=c11 -Wall -Wextra -Wpedantic -I. hs5_sdk_block.c -L. -ltiepie-hw -lm -o hs5-sdk-block
```

Prepara las dos terminales, `OUT_DIR`, `TRACE_DIR` y `SERIAL` como en la
sección anterior. Para cada fila, ejecuta el bloque de `dumpcap` de esa sección
con el `NAME` de la fila y, cuando indique que está capturando, ejecuta el
comando correspondiente en la segunda terminal. Espera al fin de cada captura
antes de iniciar la siguiente, y no reutilices nombres.

| `NAME` | Comando en la segunda terminal |
|---|---|
| `block-1mhz-a` | `LD_LIBRARY_PATH="$PWD" ./hs5-sdk-block "$SERIAL" --sample-rate 1000000 --mark-start > "$OUT_DIR/block-1mhz-a.csv" 2> "$OUT_DIR/block-1mhz-a.log"; rc=$?; echo "$rc" \| tee "$OUT_DIR/block-1mhz-a.exit"` |
| `block-500khz` | `LD_LIBRARY_PATH="$PWD" ./hs5-sdk-block "$SERIAL" --sample-rate 500000 --mark-start > "$OUT_DIR/block-500khz.csv" 2> "$OUT_DIR/block-500khz.log"; rc=$?; echo "$rc" \| tee "$OUT_DIR/block-500khz.exit"` |
| `block-1mhz-b` | `LD_LIBRARY_PATH="$PWD" ./hs5-sdk-block "$SERIAL" --sample-rate 1000000 --mark-start > "$OUT_DIR/block-1mhz-b.csv" 2> "$OUT_DIR/block-1mhz-b.log"; rc=$?; echo "$rc" \| tee "$OUT_DIR/block-1mhz-b.exit"` |

Conserva también cada log y código de salida de `dumpcap`. Comprueba en los
logs que los valores efectivos y longitudes de registro son comparables y que
no hay errores ni pérdidas. Si un CSV es incompleto, no lo utilices como
resultado. Las marcas delimitan la llamada de inicio, no la adquisición entera:
hay que examinar también los registros anteriores y posteriores y comparar las
repeticiones de 1 MHz antes de atribuir diferencias a la frecuencia.

Referencias: [captura USB en Wireshark](https://wiki.wireshark.org/CaptureSetup/USB),
[manual de dumpcap](https://www.wireshark.org/docs/man-pages/dumpcap.html) y
[campos USB de Wireshark](https://www.wireshark.org/docs/dfref/u/usb.html).

## Captura en frío: carga del firmware FX2

Todas las trazas anteriores empiezan con el HS5 **ya renumerado**: descriptor
con cadenas de fabricante/producto y una sola alternativa 0 con seis endpoints
bulk (60 bytes). En macOS, recién conectado, el HS5 muestra en cambio el
descriptor por defecto del Cypress EZ-USB FX2 (sin cadenas, alternativa 0 sin
endpoints, alternativas 1–3). La petición `0xa0` a `0xe600` es la escritura de
`CPUCS` del FX2. La hipótesis es que el SDK carga el firmware 8051 en RAM la
primera vez tras conectar el equipo; ver
[la nota de investigación](../research/usb-descriptors/fx2-bootloader-2026-12-13.md).

Para capturar esa carga hay que empezar con el HS5 **desconectado** (o sin
alimentación) y con la captura ya en marcha:

1. Desconecta el HS5. Comprueba que `lsusb -d 0e36:` no muestra nada.
2. Terminal 1:

   ```bash
   sudo dumpcap -i usbmon1 -s 0 -a duration:60 \
     -w "$HOME/hs5-usb-traces/10-frio.pcapng"
   ```

3. Conecta el HS5 y espera 3 s. Anota la salida de
   `lsusb -v -d 0e36: 2>/dev/null | grep -E 'iProduct|bNumEndpoints|bAlternateSetting'`
   (estado antes del SDK).
4. Terminal 2: `./hs5-sdk-probe --list-only; echo "exit=$?"`.
5. Repite el `lsusb -v` del paso 3 (estado después del SDK) y anota si cambió
   el número de dispositivo: una renumeración crea una dirección nueva.
6. Espera a que termine `dumpcap`.

En el Mac, desde la raíz del repositorio, extrae la imagen privada (solo se
imprimen direcciones, longitudes y SHA-256; el archivo se crea con modo 0600):

```bash
python3 research/usb_fx2_firmware_extract.py --bus 1 \
  hs5-usb-traces/10-frio.pcapng /tmp/hs5-fx2.fw
```

Si el script responde `found none`, el SDK no cargó firmware por `0xa0` en
esa captura (por ejemplo, porque el equipo no se desconectó de verdad o la
carga sigue otro camino). Guarda la salida JSON y el `lsusb` de antes/después:
son la evidencia que confirma o refuta la hipótesis. No hagas commit de
`hs5-fx2.fw` ni de la captura.
