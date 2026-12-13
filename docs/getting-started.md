# Getting started

!!! note
    At this stage you can detect and initialize the HS5 with `sigrok-cli`.
    Capturing (and therefore PulseView) needs acquisition support, which is
    the next step; see [Project status](status.md).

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
