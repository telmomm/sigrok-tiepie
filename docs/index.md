# sigrok-tiepie

Open-source [sigrok](https://sigrok.org) / PulseView support for the
**TiePie Handyscope HS5** USB oscilloscope, with native **macOS** as the
primary target and Linux as the reference platform.

TiePie publishes its `libtiepie-hw` SDK for Windows and Linux only. This
project develops an independent, upstream-quality `libsigrok` driver,
`tiepie-hs5`, so the HS5 can be used from **PulseView** and **sigrok-cli**
without TiePie software running.

!!! warning "Experimental"
    The driver detects, initializes and closes the HS5, including uploading
    its firmware after power-up. **It cannot capture samples yet**
    (next step). Acquisition itself has been proven on macOS with a
    stand-alone replay tool; see [Project status](status.md).

## At a glance

| | |
|---|---|
| Instrument | Handyscope HS5-530XM tested; [other models](hardware-support.md) |
| Platforms | macOS (Apple Silicon) tested; Linux built in CI |
| Driver | `tiepie-hs5` patch series for libsigrok ([source](https://github.com/telmomm/sigrok-tiepie/tree/main/driver)) |
| Firmware | Extracted by you from TiePie's public Linux SDK ([how](firmware.md)) |
| Generator (AWG) | Not supported by the driver ([details](generator.md)) |
| License | GPL-3.0-or-later |

## Where to go next

- **[Getting started](getting-started.md)** — build or download, extract
  firmware, run `sigrok-cli`.
- **[Hardware support](hardware-support.md)** — HS5 only, or the whole HS
  range?
- **[Project status](status.md)** — what works, what is missing, what comes
  next.
- **[USB protocol](USB_PROTOCOL.md)** — what is known about the HS5's USB
  command layer.
- **[Contributing](https://github.com/telmomm/sigrok-tiepie/blob/main/CONTRIBUTING.md)**

## How it works

```text
 PulseView / sigrok-cli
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
