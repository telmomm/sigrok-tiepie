# Preparación y prueba del HS5 en Linux

Estos pasos están pensados para Ubuntu o Debian, con el HS5 conectado por USB.
El programa de captura es experimental: el usuario informó de una ejecución
correcta con el HS5 real, pero sus mediciones deben contrastarse con una
referencia.

## 1. Copiar el proyecto

Copia la carpeta `sigrok-tiepie` desde el Mac a `~/sigrok-tiepie` en la
máquina Linux. El proyecto aún no tiene un repositorio remoto configurado.

## 2. Preparar Linux y comprobar el USB

```bash
sudo apt update
sudo apt install build-essential curl usbutils libusb-1.0-0 libudev1
uname -m
lsusb -d 0e36:
```

El último comando muestra dispositivos USB con el identificador de fabricante
de TiePie. Si no aparece ninguno, comprueba la conexión antes de continuar.

## 3. Descargar e instalar el SDK oficial

Consulta la [página oficial del SDK para Linux](https://www.tiepie.com/en/libtiepie-hw-sdk/linux)
para los requisitos y las versiones disponibles. Estos comandos descargan la
versión 1.5.7 para x86-64 o ARM64:

```bash
case "$(uname -m)" in
  x86_64) arch=x86_64 ;;
  aarch64) arch=arm64 ;;
  *) echo "Arquitectura no contemplada"; arch= ;;
esac
```

Si aparece el mensaje de arquitectura no contemplada, no ejecutes los
siguientes comandos: consulta la página oficial para elegir otro paquete.

```bash
mkdir -p ~/tiepie-sdk
cd ~/tiepie-sdk
curl -fLO "https://download.tiepie.com/Library/libtiepie-hw/libtiepie-1.5.7.debian_bookworm_${arch}.tar.gz"
tar -xzf "libtiepie-1.5.7.debian_bookworm_${arch}.tar.gz"

cat install.txt
cat install.sh
sudo ./install.sh
sudo ldconfig
sudo usermod -aG plugdev "$(id -un)"
```

El instalador copia las bibliotecas y los headers del SDK e instala reglas
udev. Después, **cierra sesión y vuelve a entrar**, y desconecta y conecta de
nuevo el HS5 para aplicar los permisos.

## 4. Compilar y detectar el dispositivo

```bash
cd ~/sigrok-tiepie
make -C examples/linux
./examples/linux/hs5-sdk-probe
```

El probe mostrará el nombre y número de serie, y consultará los canales y
modos de adquisición. No inicia ninguna adquisición. Si compartes su salida,
puedes ocultar el número de serie.

Si `lsusb` detecta el HS5 pero el probe indica `No TiePie devices found`,
comprueba los permisos del nodo correspondiente al Bus y Device de `lsusb`,
por ejemplo `ls -l /dev/bus/usb/001/004`. El usuario debe tener acceso de
lectura y escritura. Tras instalar la regla udev, reconectar el HS5 puede ser
necesario para que se aplique; los números de bus y dispositivo pueden cambiar.

## 5. Realizar una captura experimental

Conecta una señal dentro de los límites del instrumento y de la sonda.
Sustituye `NUMERO_DE_SERIE` por el que mostró el probe:

```bash
./examples/linux/hs5-sdk-block NUMERO_DE_SERIE > captura.csv 2> captura.log
echo "Resultado: $?"
cat captura.log
```

Un resultado `0` indica que el programa terminó correctamente; no garantiza
que las mediciones sean precisas. El CSV puede quedar vacío o incompleto si el
programa falla. El log contiene los parámetros efectivos de la captura.
Revisa los archivos antes de compartirlos.

### Prueba con la salida AWG

Para generar la señal de prueba con el propio HS5, conecta la salida del AWG
a CH1 con un cable adecuado. Comprueba los límites del instrumento y de
cualquier equipo conectado, y no conectes masas a potenciales incompatibles.
La salida debe estar libre de conexiones a otros circuitos que no deban recibir
la señal.

```bash
./examples/linux/hs5-sdk-block NUMERO_DE_SERIE --awg > captura-awg.csv 2> captura-awg.log
echo "Resultado: $?"
cat captura-awg.log
```

La opción explícita `--awg` solicita una senoide continua de 1 kHz y 1 V
pico a pico, con offset de 0 V. La amplitud solicitada al SDK es 0,5 V pico.
El programa comprueba que la configuración efectiva esté cerca de esos valores
y la muestra en el log antes de activar la salida. Solo acepta un dispositivo
que el SDK identifique como HS5. Sin `--awg`, no abre ni activa el generador.

El programa intenta desactivar la salida al finalizar, también después de un
error o de recibir Ctrl-C. Revisa el log y el resultado: si no puede confirmar
la desactivación, muestra un aviso y termina con error. No puede garantizarse
el apagado ante un corte de energía, una desconexión o una terminación forzada
como `SIGKILL`. La opción modifica la configuración del generador y puede
detener una generación anterior; no restaura sus ajustes.

Una ejecución correcta con el HS5 real no confirma por sí sola la amplitud ni
la frecuencia medidas. La observación inicial se documenta
[aquí](../research/acquisition-tests/linux-hs5-530xm-2026-12-06.md).

Para más detalles y limitaciones, consulta el
[README de los ejemplos Linux](../examples/linux/README.md).
Para investigar el protocolo, consulta la
[guía de captura USB](./LINUX_USB_CAPTURE.md): los CSV no contienen los
comandos USB.
