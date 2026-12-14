# Getting started

!!! note
    This page covers the native `tiepie-hs5` driver. For other TiePie
    instruments on Linux or Windows, see
    [Using tiepie-sdk](#using-tiepie-sdk-linux-windows).

## 1. Get the binaries

### Option A: release archive

Pre-built `libsigrok` + `sigrok-cli` archives for macOS (Apple Silicon) and
Linux x86-64 are attached to
[GitHub releases](https://github.com/telmomm/sigrok-tiepie/releases) and to
every [CI run](https://github.com/telmomm/sigrok-tiepie/actions/workflows/build.yml).
They do **not** contain firmware.

On macOS the archive needs Homebrew's runtime libraries and is not signed:

```sh
brew install glib libzip libusb
tar -xzf sigrok-tiepie-hs5-macos-*.tar.gz && cd sigrok-tiepie-hs5-*
xattr -dr com.apple.quarantine .
```

### Option B: build from source

=== "macOS"

    ```sh
    xcode-select --install
    brew install automake autoconf-archive libtool pkgconf glib libzip libusb
    git clone https://github.com/telmomm/sigrok-tiepie.git
    cd sigrok-tiepie
    driver/build.sh            # installs into build/prefix
    ```

    With Command Line Tools 27, linking can fail with
    `tapi error: malformed file`; use an older SDK:

    ```sh
    SDKROOT=/Library/Developer/CommandLineTools/SDKs/MacOSX15.4.sdk driver/build.sh
    ```

=== "Linux (Debian/Ubuntu)"

    ```sh
    sudo apt install git build-essential autoconf autoconf-archive automake \
      libtool pkg-config libglib2.0-dev libzip-dev libusb-1.0-0-dev
    git clone https://github.com/telmomm/sigrok-tiepie.git
    cd sigrok-tiepie
    driver/build.sh
    ```

`driver/build.sh` clones the pinned upstream libsigrok and sigrok-cli
commits, applies the driver patches, builds both and checks that
`sigrok-cli -L` lists `tiepie-hs5`.

## 2. Extract the firmware

The HS5 needs two images that belong to TiePie and are **not** distributed by
this project. Extract them from TiePie's public Linux SDK 1.5.7 (this works
on macOS too; nothing from the SDK is executed):

```sh
curl -LO https://download.tiepie.com/Library/libtiepie-hw/libtiepie-1.5.7.debian_bookworm_x86_64.tar.gz
mkdir sdk && tar -xzf libtiepie-1.5.7.debian_bookworm_x86_64.tar.gz -C sdk
python3 research/tiepie_sdk_fw_extract.py sdk/libtiepie-hw.so.1.5.7 ~/hs5-firmware
```

Downloading the SDK means accepting TiePie's licence terms. Details and
checksums: [Firmware](firmware.md).

## 3. Run

```sh
export SIGROK_FIRMWARE_DIR=~/hs5-firmware
export DYLD_LIBRARY_PATH=$PWD/build/prefix/lib   # Linux: LD_LIBRARY_PATH
build/prefix/bin/sigrok-cli -d tiepie-hs5 --scan
build/prefix/bin/sigrok-cli -d tiepie-hs5 --show -l 5
```

Expected (cold start, right after plugging in):

```text
tiepie-hs5: HS5 at 0.4 has no firmware, uploading.
ezusb: Uploading firmware 'tiepie-hs5-fx2.fw'.
tiepie-hs5: Waiting for the HS5 to renumerate.
tiepie-hs5: HS5 renumerated after 2070 ms.
tiepie-hs5: Loading 230913-byte FPGA image.
tiepie-hs5: Read 2504-byte information block.
tiepie-hs5: HS5 initialized (FPGA magic 0x47).
```

The first open after power-up takes about 3 s (firmware upload and USB
renumeration); later opens take about 0.6 s.

## 4. Capture

```sh
# One block of 10,000 samples per channel at 1 MS/s, as CSV
build/prefix/bin/sigrok-cli -d tiepie-hs5 --config samplerate=1000000 \
  --frames 1 -O csv -o capture.csv

# Five blocks at 10 MS/s with the built-in generator (10 kHz sine)
build/prefix/bin/sigrok-cli -d tiepie-hs5 \
  --config samplerate=10000000:enabled=1:pattern=sine:output_frequency=10000 \
  --frames 5 -O csv -o capture.csv

# 100,000 samples, rising-edge trigger on CH1 at 0.2 V, 20 % pre-trigger
build/prefix/bin/sigrok-cli -d tiepie-hs5 \
  --config limit_samples=100000:triggersource=CH1:triggerslope=r:triggerlevel=0.2:horiz_triggerpos=0.2 \
  --frames 1 -O csv -o capture.csv

# CH1 on the 0.8 V range (vdiv = range / 4), AC coupled
build/prefix/bin/sigrok-cli -d tiepie-hs5 -g CH1 --config vdiv=200mV:coupling=AC \
  --frames 1 -O csv -o capture.csv
```

| Option | Values |
|---|---|
| `samplerate` | 100 MHz / n: 1 kHz … 100 MHz (other values round to the nearest n) |
| `limit_samples` | record length, 16 … 16,000,000 (default 10,000) |
| `frames` | blocks to capture (0 = until stopped) |
| `vdiv` (channel group) | range / 4: 50 mV … 20 V per division (ranges 0.2 … 80 V; default 8 V) |
| `coupling` (channel group) | `DC` (default) or `AC` |
| `triggersource` | `none` (automatic trigger after 0.1 s), `CH1`, `CH2` |
| `triggerslope` | `r` rising, `f` falling, `e` either |
| `triggerlevel` | volts |
| `horiz_triggerpos` | pre-trigger fraction 0 … 1 |
| `enabled`, `pattern`, `output_frequency`, `amplitude`, `offset`, `output_duty_cycle` | generator; see [Function generator](generator.md) |

sigrok-cli applies `--config` to one channel group at a time (`-g`); other
front-ends (PulseView, the libsigrok API) can set both groups and device
options together. With a trigger source set, the driver waits for the
trigger indefinitely; frames may hold fewer pre-trigger samples than
requested when the trigger arrives right after arming.

## Using tiepie-sdk (Linux, Windows)

Install TiePie's library (Linux: the SDK package; it provides
`libtiepie-hw.so.1`), then:

```sh
sigrok-cli -d tiepie-sdk --scan
sigrok-cli -d tiepie-sdk --show
sigrok-cli -d tiepie-sdk \
  --config samplerate=10000000:limit_samples=100000:triggersource=CH1:triggerslope=r:triggerlevel=0 \
  --frames 1 -O csv -o capture.csv
sigrok-cli -d tiepie-sdk --channel-group CH1 --config vdiv=1V:coupling=AC ...
```

`vdiv` is the input range divided by 4 (the 8 V range is `vdiv=2V`).
`TIEPIE_HW_LIBRARY=/path/to/libtiepie-hw.so.1` overrides the library location.
No firmware extraction is needed: the library handles the instrument.

## Troubleshooting

| Symptom | Cause / fix |
|---|---|
| `Firmware upload failed` / file not found | `SIGROK_FIRMWARE_DIR` does not contain `tiepie-hs5-fx2.fw` and `tiepie-hs5-fpga.bin`. |
| Device not found on Linux | Missing USB permissions; install the udev rule shipped in TiePie's SDK (`45-tiepie-usb.rules`) or an equivalent rule for `0e36:*`. |
| `Device did not renumerate` | Unplug and replug the HS5, then retry. Avoid starting two sigrok programs at once right after plugging in. |
| macOS `Library not loaded` | Install `glib libzip libusb` with Homebrew and set `DYLD_LIBRARY_PATH`. |
| FPGA magic warning | Wrong or modified FPGA image; re-extract from SDK 1.5.7. |

Diagnostics on macOS: `make -C examples/macos && examples/macos/hs5-usb-probe`
reports whether the HS5 is in the `fx2-bootloader` or `firmware-running`
state without printing its serial number.
