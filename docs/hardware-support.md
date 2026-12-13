# Hardware support

**Short answer: only the Handyscope HS5 is supported, and only the
HS5-530XM has been tested.** The rest of the TiePie Handyscope range (HS3,
HS4, HS6, …) is not supported.

| Instrument | USB ID | Status |
|---|---|---|
| **Handyscope HS5-530XM** | `0e36:001b` | ✅ Tested (macOS, Apple Silicon) |
| HS5-540, HS5-220, HS5-110, HS5-055 and their XM/XMS variants | expected `0e36:001b` | ⚠️ Untested. The driver will try them; see below |
| Handyscope HS3, HS4, HS4 DIFF | different | ❌ Not supported |
| Handyscope HS6, HS6 DIFF | different | ❌ Not supported |
| WiFiScope WS4/WS6, ATS series, other TiePie instruments | different | ❌ Not supported |

## Why only the HS5?

Each TiePie instrument family has its own USB firmware, FPGA bitstream and
analog front-end. The driver contains only what has been verified on a real
HS5-530XM:

- the FX2 firmware it uploads is the HS5 image from the SDK, selected by the
  HS5 USB descriptor it contains;
- the FPGA bitstream is identified by length and SHA-256 of the HS5-530XM
  image;
- the command set, information block and sample scaling were measured on that
  unit.

**Other HS5 variants** (different maximum sample rate or resolution) present
the same USB product ID and very probably use the same FX2 firmware. Whether
they use the same FPGA bitstream and the same acquisition settings is
unknown. If you own one, please try `sigrok-cli -d tiepie-hs5 --show -l 5`
and send a
[hardware report](https://github.com/telmomm/sigrok-tiepie/issues/new?template=hardware_report.yml).

**Other families** could be added with the same approach. TiePie's SDK 1.5.7
contains seven different FX2 firmware images, so the method used here
(extract the images, record the SDK's USB traffic, replay it on macOS, then
implement the commands) would carry over, but each model needs its own
investigation and a device to test on. The driver deliberately does not
claim USB IDs it has not been tested with.

## The HS5 itself

- Two analog input channels (CH1, CH2), built-in arbitrary waveform
  generator, external trigger input.
- USB 2.0 high speed. Internally a Cypress EZ-USB FX2 microcontroller and an
  FPGA.
- After power-up the FX2 has no firmware and presents a generic descriptor.
  The host must upload the firmware, after which the device reconnects under
  the same VID:PID as "Handyscope HS5". The driver does this automatically.

Product page: [tiepie.com/en/HS5](https://www.tiepie.com/en/HS5).
