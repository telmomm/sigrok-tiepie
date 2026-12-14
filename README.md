<div align="center">

# sigrok-tiepie

**Open-source [sigrok](https://sigrok.org) support for the TiePie Handyscope HS5 USB oscilloscope, with a SmuView GUI — native macOS as the primary goal.**

[![Build](https://github.com/telmomm/sigrok-tiepie/actions/workflows/build.yml/badge.svg)](https://github.com/telmomm/sigrok-tiepie/actions/workflows/build.yml)
[![Docs](https://github.com/telmomm/sigrok-tiepie/actions/workflows/docs.yml/badge.svg)](https://telmomm.github.io/sigrok-tiepie/)
[![License: GPL v3+](https://img.shields.io/badge/license-GPL--3.0--or--later-blue.svg)](LICENSE)
[![Status: experimental](https://img.shields.io/badge/status-experimental-orange.svg)](#project-status)
[![Platforms](https://img.shields.io/badge/platform-macOS%20%7C%20Linux-lightgrey.svg)](#supported-platforms)
[![sigrok driver](https://img.shields.io/badge/sigrok-libsigrok%20driver-informational.svg)](driver/)
[![Open source](https://img.shields.io/badge/open%20source-yes-brightgreen.svg)](CONTRIBUTING.md)

[Documentation](https://telmomm.github.io/sigrok-tiepie/) ·
[Getting started](https://telmomm.github.io/sigrok-tiepie/getting-started/) ·
[Hardware support](https://telmomm.github.io/sigrok-tiepie/hardware-support/) ·
[Contributing](CONTRIBUTING.md)

</div>

---

TiePie publishes its `libtiepie-hw` SDK for Windows and Linux only, so the
Handyscope HS5 cannot be used natively on macOS. This project adds an
independent, upstream-quality `libsigrok` driver so the HS5 works in
**sigrok-cli** and in a patched **SmuView** (scope screen and generator
controls) on macOS and Linux, without TiePie software running.

> [!WARNING]
> **Experimental.** The native `tiepie-hs5` driver supports ranges, coupling,
> record length, edge trigger and the full generator, but its calibration
> values were recorded on one HS5-530XM: other units may read a few mV off
> zero and up to about 1 % off in gain. Sample rates above 100 MS/s are not
> supported yet.

## Highlights

- **Native macOS transport proven**: the HS5 is a Cypress EZ-USB FX2 device
  that needs host-loaded firmware. With that understood, a 1 kHz / 1 Vpp
  signal measured on macOS matches TiePie's own SDK within **0.1 % (CH1)** and
  **0.5 % (CH2)** rms, with no measurable inter-channel phase error
  ([evidence](research/acquisition-tests/macos-replay-2026-12-13.md)).
- **Native libsigrok driver `tiepie-hs5`** (macOS and Linux, no TiePie
  software): firmware upload from a cold start, two-channel block
  acquisition from 1 kS/s to 100 MS/s, ranges 0.2–80 V, AC/DC, records up
  to 16 M samples, edge trigger with pre-trigger, and the built-in generator
  (0.01 Hz–30 MHz, up to 24 Vpp, ±12 V offset). Every range matches TiePie's
  SDK within 0.4 %; the trigger lands on the first sample past the level.
- **SmuView for TiePie** (macOS): a patched [SmuView](https://github.com/knarfS/smuview)
  with a scope screen (Run / Single / Stop, trigger marker, Vpp / RMS /
  frequency) and controls for the generator, trigger, sample rate, record
  length and ranges. It captures and generates from one window
  ([docs](https://telmomm.github.io/sigrok-tiepie/smuview/)).
- **`tiepie-sdk` driver** (Linux and Windows): every TiePie oscilloscope
  supported by TiePie's `libtiepie-hw` library, loaded at run time.
- **No proprietary code or firmware in this repository**: users extract the
  two required images from their own copy of TiePie's SDK, as with other
  sigrok drivers (`sigrok-fwextract-*`).
- **Reproducible research**: tools for USB capture, root-free libusb
  recording, replay, sample decoding and firmware extraction, each with tests.

## Project status

| Feature | `tiepie-hs5` (native, HS5) | `tiepie-sdk` (via libtiepie-hw) |
|---|---|---|
| Platforms | macOS ✅ · Linux ✅ | Linux ✅ · Windows 🟡 untested |
| Detection, firmware upload | ✅ | ✅ (by the SDK) |
| Block acquisition, both channels, volts | ✅ | ✅ |
| Sample rate | ✅ 100 MHz / n, 1 kS/s – 100 MS/s (⏳ 200/500 MS/s) | ✅ any SDK rate (up to 500 MS/s) |
| Record length | ✅ 16 – 16,000,000 samples, frames | ✅ |
| Input range / coupling | ✅ 0.2 – 80 V, AC/DC (one unit's calibration) | ✅ all ranges, AC/DC |
| Trigger | ✅ edge (rising/falling/either) on CH1/CH2, level, pre-trigger | ✅ edge trigger, level, pre-trigger |
| Resolution | 14-bit (⏳ 8/12/16-bit modes) | ✅ |
| Generator | ✅ sine, square, triangle, ramps, DC, noise; 0.01 Hz – 30 MHz, amplitude, offset, duty cycle | ✅ sine, square, triangle, DC, noise; amplitude, offset, duty cycle |
| Other TiePie models | ❌ | ✅ in principle (anything the SDK supports) |
| GUI | ✅ SmuView (patched, in [`smuview/`](smuview/)), tested on macOS | 🟡 SmuView, untested |

Pending for the native driver: per-unit calibration (the device's
calibration block is not decoded), the interleaved 200/500 MS/s modes and the
8/16-bit resolution modes. As with TiePie's SDK, the hardware can trigger
before the pre-trigger part is recorded; frames then hold only the valid
pre-trigger samples. See
[project status](https://telmomm.github.io/sigrok-tiepie/status/).

## Supported hardware

| Instrument | `tiepie-hs5` (native) | `tiepie-sdk` |
|---|---|---|
| **Handyscope HS5-530XM** | ✅ Tested on macOS and Linux | ✅ Tested on Linux |
| Other HS5 variants | 🟡 Same USB ID, untested | 🟡 Should work |
| HS3, HS4, HS4 DIFF, HS6, HS6 DIFF, WiFiScope, other TiePie instruments | ❌ Different hardware | 🟡 Should work wherever the SDK runs (Linux, Windows) |

See [hardware support](https://telmomm.github.io/sigrok-tiepie/hardware-support/)
for the reasoning and how to help add another model.

## Supported platforms

| Platform | Status |
|---|---|
| macOS 26, Apple Silicon | `tiepie-hs5` tested on hardware |
| Linux x86-64 (Ubuntu 24.04) | Both drivers tested on hardware |
| Windows | `tiepie-sdk` written for it; not built or tested |

## Quick start

You need Homebrew (macOS) or the usual build tools (Linux), and **your own
copy** of TiePie's Linux SDK 1.5.7 to extract the firmware.

```sh
git clone https://github.com/telmomm/sigrok-tiepie.git
cd sigrok-tiepie

# 1. Build libsigrok + sigrok-cli with the tiepie-hs5 driver
brew install automake autoconf-archive libtool pkgconf glib libzip libusb
driver/build.sh                     # installs into build/prefix

# 2. Extract the two firmware images from libtiepie-hw.so.1.5.7
python3 research/tiepie_sdk_fw_extract.py /path/to/libtiepie-hw.so.1.5.7 ~/hs5-firmware

# 3. Capture both channels at 10 MS/s, with the built-in generator on
export SIGROK_FIRMWARE_DIR=~/hs5-firmware DYLD_LIBRARY_PATH=$PWD/build/prefix/lib
build/prefix/bin/sigrok-cli -d tiepie-hs5 \
  --config samplerate=10000000:enabled=1:pattern=sine:output_frequency=10000 \
  --frames 1 -O csv -o capture.csv
```

For a GUI on macOS, install `SmuView-…-tiepie-arm64.dmg` from the
[releases](https://github.com/telmomm/sigrok-tiepie/releases)
([instructions](https://telmomm.github.io/sigrok-tiepie/smuview/#install-on-macos)),
or build the patched SmuView and start it with the HS5 connected:

```sh
brew install glibmm@2.66 libsigc++@2 cmake qt@5 qwt-qt5 boost python@3.12
smuview/build.sh && smuview/run.sh
```

Prebuilt archives for macOS (arm64) and Linux (x86-64) are attached to
[releases](https://github.com/telmomm/sigrok-tiepie/releases); they never
include firmware. Full instructions:
[getting started](https://telmomm.github.io/sigrok-tiepie/getting-started/).

## Repository layout

| Path | Contents |
|---|---|
| [`driver/`](driver/) | The `tiepie-hs5` and `tiepie-sdk` libsigrok drivers as a patch series, pinned upstream commits and `build.sh` |
| [`smuview/`](smuview/) | SmuView patch series (scope screen, generator controls), pinned commit, `build.sh`, `run.sh` and the macOS installer script (`macos/build_dmg.sh`) |
| [`upstream/`](upstream/) | Patch series and pull request texts for libsigrok, sigrok-util and SmuView |
| [`docs/`](docs/) | Documentation site (GitHub Pages) and USB protocol notes |
| [`research/`](research/) | Evidence records and analysis tools: trace export/replay, libusb recorder, sample decoder, firmware extraction |
| [`examples/macos/`](examples/macos/) | macOS USB tools: descriptor probe, FX2 firmware loader, replay |
| [`examples/linux/`](examples/linux/) | Linux SDK reference programs (probe, block capture, recorded parameter sweeps) |
| [`tests/`](tests/) | Unit and functional tests (run in CI) |

## How it works

```text
SmuView / sigrok-cli
        │
    libsigrok ── tiepie-hs5 driver
        │            ├─ uploads FX2 8051 firmware (EZ-USB 0xA0 loader)
        │            ├─ configures the FPGA over bulk EP 0x02
        │            └─ command channel EP 0x01/0x81, events EP 0x88, samples EP 0x86
     libusb (IOKit on macOS, usbfs on Linux)
        │
 Handyscope HS5 (Cypress FX2 + FPGA + ADCs)
```

The protocol notes are in [docs/USB_PROTOCOL.md](docs/USB_PROTOCOL.md).

## Legal

- This project is not affiliated with or endorsed by TiePie engineering.
  "TiePie" and "Handyscope" are trademarks of their owner.
- No TiePie SDK component or firmware image is distributed here. Users obtain
  the SDK from TiePie and extract the images locally.
- The project owner reports that TiePie confirmed by phone that the SDK may be
  analyzed, protocol findings published and a driver upstreamed under
  libsigrok's license. Written confirmation is being sought.

## Contributing

Bug reports with hardware details, USB traces from other TiePie models
(shared privately) and pull requests are welcome. Please read
[CONTRIBUTING.md](CONTRIBUTING.md) and the
[Code of Conduct](CODE_OF_CONDUCT.md).

## License

[GPL-3.0-or-later](LICENSE), the same license as libsigrok.

© 2026 Telmo Miguel-Medina and contributors.
