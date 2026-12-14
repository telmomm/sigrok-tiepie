# sigrok with the experimental TiePie HS5 driver

This archive contains `libsigrok` and `sigrok-cli` built from upstream sigrok
with this project's driver patches. It is experimental.

- `tiepie-hs5`: Handyscope HS5, native USB. Two-channel acquisition at
  100 MHz / n (8 V range, 10,000 samples, automatic trigger) and the
  built-in generator. Needs the two firmware images below.
- `tiepie-sdk`: any TiePie instrument through TiePie's `libtiepie-hw`
  library, which must be installed (Linux, Windows). No firmware needed.

## Firmware is not included

The HS5 needs two images from TiePie's SDK. They are TiePie's property and
are not distributed here. Extract them from your own copy of the Linux SDK
1.5.7 (`libtiepie-hw.so.1.5.7`) with `research/tiepie_sdk_fw_extract.py` from
the project repository:

```sh
python3 research/tiepie_sdk_fw_extract.py libtiepie-hw.so.1.5.7 ~/hs5-firmware
```

## Run

```sh
export SIGROK_FIRMWARE_DIR=~/hs5-firmware
# macOS: needs Homebrew glib, libzip and libusb installed
export DYLD_LIBRARY_PATH=$PWD/lib   # Linux: LD_LIBRARY_PATH=$PWD/lib
bin/sigrok-cli -d tiepie-hs5 --scan
bin/sigrok-cli -d tiepie-hs5 --config samplerate=1000000 --frames 1 -O csv
```

On Linux the user needs access to the USB device (e.g. the udev rule from
TiePie's SDK). On macOS the binaries are not signed; remove the quarantine
attribute if needed (`xattr -dr com.apple.quarantine .`).

libsigrok and sigrok-cli are licensed under the GNU GPL v3 or later.
