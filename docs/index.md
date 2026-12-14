# sigrok-tiepie

Open-source [sigrok](https://sigrok.org) support for the
**TiePie Handyscope HS5** USB oscilloscope and a [SmuView](smuview.md) GUI, with native **macOS** as the
primary target and Linux as the reference platform.

TiePie publishes its `libtiepie-hw` SDK for Windows and Linux only. This
project provides two `libsigrok` drivers:

- **`tiepie-hs5`**: an independent, native driver for the HS5 that needs no
  TiePie software and works on macOS;
- **`tiepie-sdk`**: uses TiePie's library on Linux and Windows to support the
  whole TiePie range.

!!! warning "Experimental"
    The native driver supports ranges, coupling, record length, edge
    trigger and the generator, with calibration recorded on one HS5-530XM
    and sample rates up to 100 MS/s. See [Project status](status.md).

## At a glance

| | |
|---|---|
| Instrument | Handyscope HS5-530XM tested; [other models](hardware-support.md) |
| Platforms | macOS (Apple Silicon) and Linux tested; Windows via `tiepie-sdk` (untested) |
| Drivers | `tiepie-hs5` and `tiepie-sdk`, a patch series for libsigrok ([source](https://github.com/telmomm/sigrok-tiepie/tree/main/driver)) |
| Firmware | Extracted by you from TiePie's public Linux SDK ([how](firmware.md)) |
| Generator (AWG) | Supported by both drivers ([details](generator.md)) |
| GUI | Patched SmuView: scope screen and generator controls ([details](smuview.md)) |
| License | GPL-3.0-or-later |

## Where to go next

- **[Getting started](getting-started.md)** — build or download, extract
  firmware, run `sigrok-cli`.
- **[SmuView](smuview.md)** — capture and drive the generator from a
  window.
- **[Hardware support](hardware-support.md)** — HS5 only, or the whole HS
  range?
- **[Project status](status.md)** — what works, what is missing, what comes
  next.
- **[USB protocol](USB_PROTOCOL.md)** — what is known about the HS5's USB
  command layer.
- **[Contributing](https://github.com/telmomm/sigrok-tiepie/blob/main/CONTRIBUTING.md)**

## How it works

```text
 SmuView / sigrok-cli
          │
      libsigrok ── tiepie-hs5 driver
          │            │  1. FX2 8051 firmware   → vendor request 0xA0
          │            │  2. device renumerates (same VID:PID)
          │            │  3. FPGA bitstream      → bulk EP 0x02
          │            │  4. commands/replies    ↔ bulk EP 0x01 / 0x81
          │            │  5. samples             ← bulk EP 0x86
       libusb
          │
   Handyscope HS5 (Cypress EZ-USB FX2 + FPGA)
```

This project is not affiliated with or endorsed by TiePie engineering.
"Handyscope" and "TiePie" are trademarks of their owners.
