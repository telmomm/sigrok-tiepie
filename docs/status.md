# Project status

**Experimental.** Last updated 2026-12-14.

The project provides two libsigrok drivers:

- **`tiepie-hs5`**: native driver for the Handyscope HS5. It talks USB
  directly and needs no TiePie software, so it runs on macOS.
- **`tiepie-sdk`**: wraps TiePie's own `libtiepie-hw` library. It supports
  every instrument that library supports, but only where TiePie publishes it
  (Linux, Windows).

| Feature | `tiepie-hs5` | `tiepie-sdk` |
|---|---|---|
| Platforms | ✅ macOS · ✅ Linux | ✅ Linux · 🟡 Windows untested |
| Detection, firmware upload after power-up | ✅ | ✅ |
| Block acquisition, both channels, volts | ✅ | ✅ |
| Sample rate | ✅ 100 MHz / n (1 kS/s – 100 MS/s) | ✅ up to 500 MS/s |
| Record length | ✅ 16 – 16,000,000 samples, frames | ✅ |
| Input range, coupling | ✅ 0.2 – 80 V, AC/DC | ✅ |
| Trigger | ✅ edge (rising/falling/either) on CH1/CH2, level in volts, pre-trigger | ✅ edge, level, pre-trigger |
| Resolution | 14-bit only | ✅ 8/12/14/16-bit |
| Built-in generator | ✅ sine, square, triangle, ramps, DC, noise; 0.01 Hz – 30 MHz, amplitude, offset, duty cycle | ✅ waveform, frequency, amplitude, offset, duty cycle |
| Other TiePie models | ❌ | ✅ in principle |
| GUI | ✅ SmuView (patched), tested on macOS | 🟡 SmuView, untested |
| PulseView | Not covered by this repository | Not covered by this repository |
| Upstream sigrok submission | ⏳ after per-unit calibration | Unlikely (depends on a proprietary library) |

## Evidence (native driver, HS5-530XM, Linux and macOS)

The HS5's own generator, looped back to CH1 and CH2:

- **Ranges**: 0.2 – 8 V read amplitude within 0.4 % and offset within
  1.5 mV on both channels; 20 – 80 V match TiePie's SDK, including its
  ≈ 50 mV offset on those ranges. The conversion
  `V = (raw − 32769.5) · range / 32640` reproduces the SDK's samples to
  about 1 LSB on every range.
- **Sample rates**: 15 rate/signal combinations from 1 kS/s (10 Hz) to
  100 MS/s (25 MHz), frequency error ≤ 0.005 %; amplitude drops above
  200 kHz exactly as with the SDK (0.805 Vpp at 1 MHz, loop-back
  bandwidth).
- **Record length**: 1,000 to 4,000,000 samples without seams; a 1 M
  sample frame takes about 1 s at 1 MS/s plus 0.1 s to read.
- **Trigger**: 24 frames, CH1 and CH2, rising/falling/either, levels from
  −0.45 V to 0.25 V: the trigger sample is always the first sample past
  the level. Stopping while waiting for a trigger and starting again works.
- **Generator**: 0.1 – 20 Vpp within 0.5 %, offset −1 … +2 V within
  0.4 %, square duty cycle exact, DC level within 0.4 %, noise with the
  expected rms, sine from 0.5 Hz to 25 MHz.

## Known limitations of the native driver

| Item | Notes |
|---|---|
| Per-unit calibration | Offset DAC words, ADC trims and the gain of the 20–80 V ranges were recorded on one HS5-530XM. Other units may read a few mV off zero and up to ≈ 1 % off in gain. The device's information block looks encrypted or compressed. |
| Generator calibration | Amplitude and offset DAC slopes were fitted on the same unit. |
| Pre-trigger | As with TiePie's SDK, the hardware may trigger before the pre-trigger part is recorded; frames then carry only the valid pre-trigger samples (shorter frames). |
| 200 / 500 MS/s | Interleaved mode with other Si5338, ADC-mapping and serial settings; not implemented. |
| 8 / 16-bit resolution | 12- and 14-bit are the same hardware setting; 8-bit and 16-bit (averaging) modes not exposed. |

The decoding used recorded SDK sessions: `examples/linux/hs5_sdk_sweep.sh`
changes one setting at a time while `research/libusb_record_preload.c`
records the USB traffic, with no root needed. The decoded protocol is in
[USB protocol](USB_PROTOCOL.md).
