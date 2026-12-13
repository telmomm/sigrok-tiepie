# macOS USB descriptor probe

This read-only probe lists device and configuration descriptors for USB devices
with TiePie's vendor ID (`0e36`). It does not open the device, claim an
interface, send commands, or start an acquisition. A matching vendor ID does
not by itself identify an HS5 or establish protocol compatibility.

With Xcode Command Line Tools, `pkg-config`, and `libusb-1.0` available, run
from the repository root:

```sh
make -C examples/macos
./examples/macos/hs5-usb-probe
```

If the linker reports an unsupported architecture in the selected macOS SDK,
select another installed SDK when building, for example:

```sh
SDKROOT=/Library/Developer/CommandLineTools/SDKs/MacOSX15.4.sdk make -C examples/macos
```

Only use that path if the SDK is installed locally. This is separate from the
Linux SDK programs in `examples/linux/`, which cannot link against TiePie's
Linux libraries on macOS. Endpoint attributes are the raw USB descriptor
values; no HS5 command or endpoint role has been inferred.

## Private replay

These are investigation-only replay tools. Neither tool contains or prints USB
payloads:

- `research/usb_trace_replay_export.py` converts a private Linux `usbmon`
  capture into a mode-`0600` replay under `/tmp` or another ignored location.
- `research/usb_trace_replay.py` executes that private file on macOS through
  the installed Homebrew `libusb`.

The Python replay is useful for quick investigation. The C replay can be built
with an installed supported SDK:

```sh
SDKROOT=/Library/Developer/CommandLineTools/SDKs/MacOSX15.4.sdk \
  make -C examples/macos hs5-usb-replay hs5-iousb-replay
```

`hs5_usb_replay.c` and `hs5_iousb_replay.m` therefore separate `libusb` and
IOUSBHost behavior from the macOS 27 linker issue.

`hs5-iousb-replay.m` repeats the same investigation directly through Apple's
IOUSBHost framework, bypassing `libusb`. It reproduces the same endpoint-state
failure and is retained as host-backend evidence.

From the repository root:

```sh
python3 research/usb_trace_replay_export.py --bus 1 --device 8 \
  PRIVATE_CAPTURE.pcapng /tmp/hs5-m1.replay
python3 research/usb_trace_replay.py /tmp/hs5-m1.replay
rm -f /tmp/hs5-m1.replay
```

This is protocol-investigation evidence, not a supported sigrok driver. Before
2026-12-13 the first bulk OUT to endpoint `0x01` timed out because the HS5 was
still in the FX2 bootloader state: no firmware had been loaded. See
[the revised diagnosis](../../research/usb-descriptors/fx2-bootloader-2026-12-13.md).

## FX2 firmware state and loading

```sh
SDKROOT=/Library/Developer/CommandLineTools/SDKs/MacOSX15.4.sdk \
  make -C examples/macos
examples/macos/hs5-usb-probe        # "Firmware state: ..." line
examples/macos/hs5-fx2-load /tmp/hs5-fw/tiepie-hs5-fx2.fw
examples/macos/hs5-usb-probe        # should now say firmware-running
examples/macos/hs5-usb-replay /tmp/hs5-m1.replay /tmp/hs5-data.bin
```

Produce the private images from your own copy of TiePie's Linux SDK 1.5.7
(nothing from the SDK is executed):

```sh
python3 research/tiepie_sdk_fw_extract.py PATH/libtiepie-hw.so.1.5.7 /tmp/hs5-fw
# -> /tmp/hs5-fw/tiepie-hs5-fx2.fw and tiepie-hs5-fpga.bin (mode 0600)
```

Alternatively `research/usb_fx2_firmware_extract.py` rebuilds the FX2 image
from a Linux cold-plug capture (see the Linux capture guide). The
loader mirrors libsigrok's `ezusb_upload_firmware()`; it refuses to upload when
firmware is already running unless `--force` is given. The firmware stays in
RAM until the HS5 loses power, so it must be reloaded after every reconnect.
`hs5-usb-replay` now stays in alternate 0 (as the official SDK does) and
refuses to run in the bootloader state. Re-export replay files with the
current `usb_trace_replay_export.py`: it marks records the SDK only sent after
a `0x88` event (flag `0x01`) and the SDK's idle time before bulk submissions
(flag `0x02`, milliseconds in `wIndex`). Both are required for valid samples;
see [the macOS acquisition record](../../research/acquisition-tests/macos-replay-2026-12-13.md).
The optional second argument writes the raw `0x86` packets for
`research/usb_trace_decode.py`; `HS5_REPLAY_VERBOSE=1` logs every transfer and
the one-byte `0x88` event codes. `hs5_iousb_replay.m` and
`research/usb_trace_replay.py` still select alternate 1 and are kept only as
records of the earlier investigation.

## Recording a reference on Linux without root

When `usbmon` needs `sudo` that is not available, record the SDK's libusb
calls instead (on the Linux host; only `libusb.h` is needed to build):

```sh
cc -shared -fPIC -O2 -I. research/libusb_record_preload.c \
  -o libusb_record_preload.so -ldl -lpthread
HS5_RECORD=$HOME/private/awg.usbrec LD_PRELOAD=$PWD/libusb_record_preload.so \
  ./hs5-sdk-block SERIAL --awg > awg.csv
```

Then on the Mac:

```sh
python3 research/libusb_record_to_replay.py awg.usbrec /tmp/awg.replay
examples/macos/hs5-usb-replay /tmp/awg.replay /tmp/awg-data.bin
```

The recording contains all USB payloads; keep it private.
`HS5_REPLAY_DELAY_SCALE` multiplies the recorded SDK idle delays for
settling experiments.
