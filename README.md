<div align="center">

# sigrok-tiepie

**Open-source [sigrok](https://sigrok.org) / PulseView support for the TiePie Handyscope HS5 USB oscilloscope — with native macOS as the primary goal.**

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
**PulseView** and **sigrok-cli** on macOS and Linux, without TiePie software
running.

> [!WARNING]
> **Experimental.** The driver currently detects, initializes and closes the
> HS5. **Acquisition is not implemented in the driver yet** yet,
> so PulseView can list the device but cannot capture with it. Acquisition
> has been proven on macOS with a stand-alone USB replay tool (see below).

## Highlights

- **Native macOS transport proven**: the HS5 is a Cypress EZ-USB FX2 device
  that needs host-loaded firmware. With that understood, a 1 kHz / 1 Vpp
  signal measured on macOS matches TiePie's own SDK within **0.1 % (CH1)** and
  **0.5 % (CH2)** rms, with no measurable inter-channel phase error
  ([evidence](research/acquisition-tests/macos-replay-2026-12-13.md)).
- **libsigrok driver `tiepie-hs5`**: firmware upload from a cold start,
  renumeration, FPGA configuration and device identification through
  `sigrok-cli`, in about 2.7 s.
- **No proprietary code or firmware in this repository**: users extract the
  two required images from their own copy of TiePie's SDK, as with other
  sigrok drivers (`sigrok-fwextract-*`).
- **Reproducible research**: tools for USB capture, root-free libusb
  recording, replay, sample decoding and firmware extraction, each with tests.

## Project status

| Feature | Status |
|---|---|
| Detection (`--scan`), firmware upload after power-up | ✅ Works on macOS |
| Open / initialize (FPGA, information block) / close | ✅ Works on macOS |
| Channels CH1 and CH2 listed | ✅ |
| Block acquisition of both channels with scaled samples | ⏳ Next — proven with a stand-alone replay tool, not yet in the driver |
| Ranges, sample rates, record length, trigger | ⏳ Planned |
| PulseView capture | ⏳ Needs acquisition |
| Linux | 🟡 Driver builds in CI; not yet run on hardware |
| Function generator (AWG) | ❌ Not supported |
| Submission to upstream sigrok | ⏳ Planned once acquisition is stable |

The function generator (AWG) of the HS5 is **not supported** by the driver;
see [Function generator](https://telmomm.github.io/sigrok-tiepie/generator/).

## Supported hardware

| Instrument | Status |
|---|---|
| **Handyscope HS5-530XM** (`0e36:001b`) | Tested — the only instrument verified so far |
| Other HS5 variants | Same USB ID and very likely the same firmware path, but **untested**; the FPGA image may differ per variant |
| Handyscope HS3, HS4, HS4 DIFF, HS6, HS6 DIFF, WiFiScope, other TiePie instruments | **Not supported** — different USB IDs, firmware and FPGA images |

See [hardware support](https://telmomm.github.io/sigrok-tiepie/hardware-support/)
for the reasoning and how to help add another model.

## Supported platforms

| Platform | Status |
|---|---|
| macOS 26, Apple Silicon | Primary target; driver and replay tested on hardware |
| Linux x86-64 | Reference platform for USB captures; driver built in CI |
| Windows | Not targeted yet |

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

# 3. Detect and open the HS5
export SIGROK_FIRMWARE_DIR=~/hs5-firmware DYLD_LIBRARY_PATH=$PWD/build/prefix/lib
build/prefix/bin/sigrok-cli -d tiepie-hs5 --show
```

```text
tiepie-hs5:conn=0.4 - TiePie Handyscope HS5 with 2 channels: CH1 CH2
```

Prebuilt archives for macOS (arm64) and Linux (x86-64) are attached to
[releases](https://github.com/telmomm/sigrok-tiepie/releases); they never
include firmware. Full instructions:
[getting started](https://telmomm.github.io/sigrok-tiepie/getting-started/).

## Repository layout

| Path | Contents |
|---|---|
| [`driver/`](driver/) | The `tiepie-hs5` libsigrok driver as a patch series, pinned upstream commits and `build.sh` |
| [`docs/`](docs/) | Documentation site (GitHub Pages) and USB protocol notes |
| [`research/`](research/) | Evidence records and analysis tools: trace export/replay, libusb recorder, sample decoder, firmware extraction |
| [`examples/macos/`](examples/macos/) | macOS USB tools: descriptor probe, FX2 firmware loader, replay |
| [`examples/linux/`](examples/linux/) | Linux SDK reference programs (probe, block capture with optional AWG) |
| [`tests/`](tests/) | Unit and functional tests (run in CI) |

## How it works

```text
PulseView / sigrok-cli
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
