# Function generator (AWG)

The HS5 has a built-in arbitrary waveform generator. Both drivers support it
through the standard libsigrok signal-generator keys.

| Key | `tiepie-hs5` | `tiepie-sdk` |
|---|---|---|
| `enabled` | ✅ | ✅ |
| `pattern` | sine, square, triangle, ramp-up, ramp-down, dc, noise | sine, square, triangle, dc, noise |
| `output_frequency` (Hz) | ✅ 0.01 Hz – 30 MHz (noise: update rate / 2) | ✅ |
| `amplitude` (Vpp) | ✅ 0 – 24 Vpp | ✅ |
| `offset` (V) | ✅ −12 … +12 V | ✅ |
| `output_duty_cycle` (%) | ✅ (square, triangle) | ✅ (square, triangle) |

## Using it

```sh
sigrok-cli -d tiepie-hs5 \
  --config enabled=1:pattern=square:output_frequency=1000:amplitude=2:offset=0.5:output_duty_cycle=25 \
  --frames 1 -O csv -o capture.csv
```

With the native driver, generator settings take effect when the next
acquisition starts. Disabling the generator, or closing the device, stops the
output immediately. Connect the generator output only to circuits that
tolerate it.

## How the native driver does it

Decoded from recorded SDK sessions and validated by capturing the output:

- the waveform is uploaded on bulk endpoint `0x04` (command `0x09`, then
  `0x08`): 14-bit samples, left-aligned offset-binary 16-bit little-endian;
- it plays at 240 MHz / (d + 1), with the divider d in FPGA register `0x49`
  and the buffer length in registers `0x4d`/`0x51`. Short periods are
  repeated to fill at least 1024 samples (shorter buffers do not play
  correctly), long ones use the smallest divider that fits 4 Mi samples;
- noise is a 512 Ki-sample random sequence updated at twice the frequency;
- I²C `0x20` register 2 selects the output range (0.12, 1.2 or 12 V peak;
  `0x06`, `0x05`, `0x04`);
- a quad 12-bit DAC on I²C `0x1f` sets the amplitude (channel 1, linear per
  range), the offset (channel 0, 160 counts per volt) and two trims
  (channels 2 and 3). The slopes were fitted on one HS5-530XM;
- the output is switched through I²C `0x20` register 3, with the SDK's
  settling times.

Measured on an HS5-530XM: amplitude 0.1–20 Vpp within 0.5 %, offset −1 to
+2 V within 0.4 %, sine from 0.5 Hz to 25 MHz with ≤ 0.005 % frequency
error. Above about 200 kHz the looped-back amplitude falls (0.8 Vpp at
1 MHz for 1 Vpp), identically with TiePie's SDK.
