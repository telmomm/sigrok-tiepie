# Hardware support

There are two drivers with different coverage:

- **`tiepie-hs5`** (native, works on macOS): **Handyscope HS5 only**.
- **`tiepie-sdk`** (uses TiePie's `libtiepie-hw`): **any instrument the
  library supports**, but only on Linux and Windows, where TiePie publishes
  it.

| Instrument | USB ID | `tiepie-hs5` | `tiepie-sdk` |
|---|---|---|---|
| **Handyscope HS5-530XM** | `0e36:001b` | ✅ Tested (macOS, Linux) | ✅ Tested (Linux) |
| HS5-540/220/110/055 and XM/XMS variants | `0e36:001b` | 🟡 Untested; FPGA image and ranges may differ | 🟡 Should work |
| WiFiScope WS5 (USB) | `0e36:001b` | ❌ Not attempted | 🟡 Should work |
| Handyscope HS4, HS4 DIFF, WiFiScope WS4 DIFF | `0e36:000b` | ❌ | 🟡 Should work |
| Handyscope HS3 | `0e36:0009` (probable) | ❌ | 🟡 Should work |
| Handyprobe HP3 | `0e36:0013` | ❌ | 🟡 Should work |
| TP450 | `0e36:0040` | ❌ | 🟡 Should work |
| Handyscope HS6, HS6 DIFF, WiFiScope WS6 | USB 3 (Cypress FX3) | ❌ | 🟡 Should work |

"Should work" means the driver uses only the SDK's generic API, so no
model-specific code is involved, but nobody has run it with that instrument
yet. Please report results with the
[hardware report](https://github.com/telmomm/sigrok-tiepie/issues/new?template=hardware_report.yml)
template.

## Why the native driver is HS5-only

TiePie's SDK 1.5.7 contains device images for at least five hardware designs:
FX2 firmware for USB IDs `0009`, `000b`, `0013`, `001b` and `0040`, two
Cypress FX3 (USB 3) images, and about ten FPGA bitstreams. Each design has
its own front-end, clocking and command details. The native driver contains
only what was decoded and verified on an HS5-530XM. Adding another family
needs that instrument and the same method: extract its images from the SDK,
record SDK sessions with `research/libusb_record_preload.c`, replay them,
then implement the commands.

## Choosing a driver

| You have | On macOS | On Linux / Windows |
|---|---|---|
| HS5 | `tiepie-hs5` | either; `tiepie-sdk` adds 200/500 MS/s, other resolutions and TiePie's per-unit calibration |
| Another TiePie instrument | not possible yet | `tiepie-sdk` |

`tiepie-sdk` needs TiePie's library installed (`libtiepie-hw.so.1` on Linux,
`libtiepie-hw.dll` on Windows) or its path in `TIEPIE_HW_LIBRARY`. Without
it the driver finds nothing and stays out of the way.

## The HS5 itself

- Two 16-bit channels (resolution depends on mode), built-in arbitrary
  waveform generator, external trigger input.
- USB 2.0 high speed; Cypress EZ-USB FX2, Si5338 clock generator, FPGA,
  ring-buffer sample memory.
- After power-up the FX2 has no firmware. The native driver uploads it
  automatically, and the device reconnects as "Handyscope HS5".

Product page: [tiepie.com/en/HS5](https://www.tiepie.com/en/HS5).
