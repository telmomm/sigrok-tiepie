tiepie-hs5: New driver for the TiePie Handyscope HS5

This adds a native driver for the TiePie Handyscope HS5 USB oscilloscope
(two channels, 14-bit, up to 100 MS/s, built-in function generator). It
talks to the instrument directly over libusb and needs no vendor software,
so it also works on macOS, where TiePie offers no SDK.

## What it supports

- Firmware: uploads the Cypress FX2 firmware when the HS5 comes up
  without it, waits for renumeration (same VID:PID 0e36:0018), then
  configures the FPGA. Both images are listed in README.devices and can
  be extracted with `sigrok-fwextract-tiepie-hs5` (sigrok-util pull
  request: <link>).
- Acquisition: block mode on CH1 and CH2, scaled to volts.
  - SAMPLERATE: 100 MHz / n, listed from 1 kHz to 100 MHz.
  - LIMIT_SAMPLES: 16 to 16 M samples. LIMIT_FRAMES: frames (0 means
    continuous).
- Per channel group: VDIV (ranges 0.2 V to 80 V full scale, VDIV = range
  / 4) and COUPLING (DC, AC).
- Trigger:
  - TRIGGER_SOURCE: none, CH1 or CH2. TRIGGER_SLOPE: r, f or e.
  - TRIGGER_LEVEL in volts and HORIZ_TRIGGERPOS (pre-trigger fraction).
  - SR_DF_TRIGGER marks the trigger point in the stream.
- Generator:
  - ENABLED, and PATTERN_MODE: sine, square, triangle, ramp-up,
    ramp-down, DC or noise.
  - OUTPUT_FREQUENCY: 0.01 Hz to 30 MHz.
  - AMPLITUDE: Vpp, up to 24. OFFSET: up to ±12 V. DUTY_CYCLE.
- Settings may change while an acquisition runs, as front ends that keep
  the session open do (e.g. SmuView). They are applied in the session
  thread before the next record is armed.

## Testing

HS5-530XM on macOS 26 (Apple Silicon) and on Ubuntu 24.04 (x86-64). The
generator was looped back to both inputs, and results were compared with
TiePie's own SDK (libtiepie-hw 1.5.7) on the same unit:

- Ranges 0.2 V to 8 V: amplitude within 0.4 % and offset within 1.5 mV.
  On 20 V to 80 V the driver matches the SDK, including its ~50 mV
  offset on those ranges.
- Sample rates: 15 rate/frequency pairs from 1 kS/s to 100 MS/s, with a
  frequency error ≤ 0.005 %.
- Records of 1 k to 4 M samples, without seams.
- Trigger: rising, falling and either edge on both channels, at levels
  from −0.45 V to +0.25 V. The trigger sample is the first sample past
  the level.
- Generator: amplitude (0.1–20 Vpp) and offset within 0.5 %. Square
  duty cycle, DC and noise checked.

The driver builds without warnings with `-Wall -Wextra`.

## Known limitations

- **Calibration**: the front-end calibration values (offset DACs, ADC
  trims and gains per range) were measured on one unit. The calibration
  block stored in each HS5 is read at open but not decoded yet, so other
  units may read a few mV off zero and up to about 1 % off in gain.
  Decoding that block is the next step. Comments on whether this should
  block the merge are welcome.
- The 200 and 500 MS/s modes (channel interleaving) and the 8/12/16-bit
  resolution modes are not supported.
- As with TiePie's SDK, the HS5 can trigger before the pre-trigger part
  of the record has been filled. A frame then holds only the valid
  pre-trigger samples.

## How the protocol was obtained

The protocol was decoded from USB traffic recorded while TiePie's SDK
drove the instrument on Linux, and from parameter sweeps of the SDK.
No vendor code is included. Notes and tools:
https://github.com/telmomm/sigrok-tiepie (docs/USB_PROTOCOL.md).
