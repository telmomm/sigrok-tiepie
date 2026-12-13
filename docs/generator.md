# Function generator (AWG)

The HS5 has a built-in arbitrary waveform generator. **The `tiepie-hs5`
driver does not support it**, and it is not part of the first release, which
targets oscilloscope acquisition only.

## What you can do today

| Need | Option |
|---|---|
| Generate a signal with the HS5 on Linux or Windows | TiePie's own software or the `libtiepie-hw` SDK. [`examples/linux/hs5_sdk_block.c`](https://github.com/telmomm/sigrok-tiepie/blob/main/examples/linux/hs5_sdk_block.c) has an opt-in `--awg` mode (1 kHz, 1 Vpp sine) used to validate this project. |
| Generate a signal on macOS | Not supported. The replay tools can repeat a recorded SDK session that included the generator, but that is a research tool, not a user feature. |
| Use another generator with PulseView | Any external function generator works; PulseView only sees the HS5's inputs. |

## What is known

From USB recordings of SDK sessions with the generator enabled:

- generator data are sent on bulk endpoint `0x04`;
- two commands, `0x08` and `0x09`, appear only when the generator is used;
- I²C transactions to some on-board devices are probably the output
  amplitude and offset path.

None of this is decoded or implemented. See
[USB protocol](USB_PROTOCOL.md#command-layer-provisional-2026-12-13).

## Could it be added?

Possibly, after acquisition is complete. libsigrok has a signal-generator
device model, used for example by some bench function generators, and the
generator could be offered through `sigrok-cli --config`. PulseView has no
generator controls, however, so even with driver support you would configure
the generator from `sigrok-cli` or another libsigrok client, not from the
PulseView window. Contributions are welcome; see
[CONTRIBUTING](https://github.com/telmomm/sigrok-tiepie/blob/main/CONTRIBUTING.md).
