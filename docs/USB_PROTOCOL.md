# USB Protocol Investigation

**Status:** USB descriptors were observed on macOS and three Linux usbmon
captures of the user's HS5-530XM have been reviewed at the transfer-metadata
level. No vendor command semantics or native acquisition protocol have been
established.

See the [descriptor observation](../research/usb-descriptors/macos-2026-12-06.md).

Investigate only with hardware and software that may lawfully be analyzed, and
document the source and publication permissions for every protocol artifact.

Do not infer HS5 protocol details from another manufacturer's sigrok driver or
from another TiePie model. Keep raw captures local until their contents and
redistribution status have been reviewed.

The [Linux capture guide](./LINUX_USB_CAPTURE.md) describes separate SDK
discovery, oscilloscope-open and block-acquisition traces.

## Initial Linux usbmon observations

On 2026-12-06 the user captured three 1.5.7 SDK runs on Linux x86-64:
`--list-only`, normal probe, and block capture without enabling the AWG. The
SDK reported success for all three. The user reported zero drops from dumpcap;
the block trace was repeated after an earlier trace appeared to miss the run.
The private captures include other USB traffic and are not committed.

The following counts were obtained with TShark 4.4.9 filtering for the HS5's
bus 1, device address 8. Bus/device addresses are session-specific.

| Trace | HS5 URB records | Other bus records | Successful bulk completions on `0x86` |
|---|---:|---:|---:|
| List only | 2306 | 6 | 0 |
| Open/probe | 1156 | 6 | 0 |
| Block | 2360 | 6 | 2, each 22,048 bytes |

All three traces include many bulk transfers on endpoints `0x01` and `0x81`,
and an outgoing `0x02` transfer of 230,913 bytes per observed sequence. The
list-only trace contains two such sequences; the open/probe and block traces
contain one each. `--list-only` therefore does not imply USB-passive discovery.
The two `0x86` completions were observed in the block trace, but their purpose,
channel mapping and sample encoding are **not established** by correlation.
No packet had `frame.cap_len < frame.len`; the observed large outgoing
submissions and both `0x86` completions contain their reported data lengths.
This does not prove that the entire acquisition was captured or that no
lower-level events were missed.

The captures contain nonzero status values for submitted URBs and a small
number of nonzero completions. Their meaning and the device lifecycle need
further investigation; they should not all be counted as failed transactions.
Do not infer command semantics from endpoint or length alone. Next, isolate
individual configuration changes with repeatable traces and explicit operation
markers, then compare data and lifecycle behavior before attempting a native
implementation.

## Reproducible metadata summary

With Python 3 and TShark installed, run from the repository root, using the
bus and device address recorded for the specific captures:

```sh
python3 research/usb_trace_summary.py --bus 1 --device 8 \
  hs5-usb-traces/sesion-oVuZD06k/01-listado.pcapng \
  hs5-usb-traces/sesion-oVuZD06k/02-apertura.pcapng \
  hs5-usb-traces/sesion-oVuZD06k/04-bloque-repetido.pcapng
```

The paths and addresses above refer to the current local session and need
updating for other traces. The JSON report groups URBs by event type, transfer
type, endpoint and status, and successful bulk completions by reported lengths.
It counts target records and frame truncation; it does not print USB payloads.
The output can still contain private local paths and device addresses, so
review it before sharing. A zero truncation count does not prove that the
USB capture was complete, that no URBs were dropped, or that payloads contain
all expected data. The tool fails for a missing capture, TShark failure or a
filter with no matching records.

For one marked experiment capture and its corresponding log, use:

```sh
python3 research/usb_trace_summary.py --bus 1 --device 8 \
  --window-log hs5-usb-traces/experimento/get-rate.log \
  hs5-usb-traces/experimento/get-rate.pcapng
```

Replace paths and addresses with the actual values. The inclusive window is
defined by the two realtime markers in the log; the capture and experiment must
run on the same host and its clock must not change during the run. A window
with zero records is valid, but the complete capture must contain HS5 records.
The SDK may perform transfers asynchronously outside the window, and temporal
overlap alone does not establish causality or command semantics. Inspect the
experiment exit code and SDK status separately; the analyzer does not validate
the operation's success.

## Marked configuration experiments

On 2026-12-06, four separate captures were obtained from the HS5-530XM on
Linux x86-64 using SDK 1.5.7. Each run opened the scope, made one marked
operation and closed it. No generator or acquisition was started. The user
authorized the configuration changes. Each SDK operation and capture exited
successfully; dumpcap reported zero drops.

| Operation | Requested | SDK-returned value | HS5 URBs in window |
|---|---:|---:|---:|
| get sample rate | — | 200 MHz | 0 |
| set sample rate | 500 kHz | 500 kHz | 0 |
| get CH1 range | — | 80 V | 0 |
| set CH1 range | 4 V | 4 V | 0 |

Each complete capture contained 1,156 HS5 URBs, with no truncated frames:
1,151 before and five after the marked call. The calls lasted approximately
0.041–0.098 ms; the nearest URBs after each call appeared approximately
0.98–1.83 ms later. There were no URBs between the markers. This does not
prove that the SDK used a cache, that the setters generated no USB traffic, or
that later transfers belong to those operations: they may also include closing
and other asynchronous work. No protocol semantics have been identified.

Separate post-checks reopening the oscilloscope reported 200 MHz and 80 V,
respectively. This observation does not establish whether configuration
persisted between handles or why these values were returned. The raw traces
and logs remain private and excluded from Git.

A positional comparison of the four captures found the same sequence of
event type, transfer type, endpoint, status, URB length and captured-data
length across all 1,156 records. The values of TShark's `usb.capdata` and
`usb.data_fragment` fields also matched at every corresponding position.
In the rate-read capture these fields had the reported data length in 574 of
577 records reporting captured data; the remaining three were not covered.
This is not a comparison of all raw payload bytes and does not establish that
the SDK performed no configuration-related work. In all four captures the
five records following the marker had the same metadata sequence; that alone
cannot distinguish asynchronous operations from closing activity.

## Marked block start: A/B/A and B/A/B

The [capture guide](./LINUX_USB_CAPTURE.md#comparación-del-inicio-de-adquisición)
describes the initial three separate block acquisitions run on the HS5-530XM on
2026-12-06. The requested and SDK-reported rates were 1 MHz, 500 kHz and
1 MHz. A second sequence inverted the order: 500 kHz, 1 MHz and 500 kHz.
Each run reported 10,000 samples, 8 V ranges on both channels and
a 100 ms trigger timeout. The generator was not opened. All commands
succeeded, dumpcap reported zero drops and each CSV has 10,000 sample rows.

Each trace contains 2,360 HS5 URBs, including 1,156 during the marked
`start` call, with no truncated frames. Start calls lasted approximately
128–157 ms. All six positional metadata sequences match. Of the 1,176 records
whose selected data-field lengths match `usb.data_len` and whose frames were
not truncated, five vary within the 1 MHz group and four within the 500 kHz
group (these counts can overlap). Three further records have identical selected
fields within each group but different fields between the groups: two
submissions to endpoint `0x01` (8 and 63 bytes) during start and one six-byte
completion on `0x81` after it. These differences are repeatable in this limited
experiment but are not identified commands or proof that they encode the rate.
The selected fields and matching lengths do not prove complete payload coverage.
These traces and measurements remain private.

With TShark and Python 3, repeat the comparison from the repository root:

```sh
python3 research/usb_trace_compare.py --bus 1 --device 8 \
  --logs hs5-usb-traces/block-exp-2egzpzWE/block-1mhz-a.log \
         hs5-usb-traces/block-exp-2egzpzWE/block-500khz.log \
         hs5-usb-traces/block-exp-2egzpzWE/block-1mhz-b.log \
  --repeat-a hs5-usb-traces/block-exp-2egzpzWE/block-1mhz-control.pcapng \
             hs5-usb-traces/block-exp-2egzpzWE/block-1mhz-control.log \
  --repeat-b hs5-usb-traces/block-exp-2egzpzWE/block-500khz-a.pcapng \
             hs5-usb-traces/block-exp-2egzpzWE/block-500khz-a.log \
  --repeat-b hs5-usb-traces/block-exp-2egzpzWE/block-500khz-b.pcapng \
             hs5-usb-traces/block-exp-2egzpzWE/block-500khz-b.log \
  hs5-usb-traces/block-exp-2egzpzWE/block-1mhz-a.pcapng \
  hs5-usb-traces/block-exp-2egzpzWE/block-500khz.pcapng \
  hs5-usb-traces/block-exp-2egzpzWE/block-1mhz-b.pcapng
```

The tool compares records strictly by position and rejects differing record
counts or metadata rather than guessing alignment. It compares only
`usb.capdata` and `usb.data_fragment`, skips truncated frames and records
where their combined length differs from the reported data length, and never
prints data bytes. It also excludes records that differ within either group.
`--repeat-a` and `--repeat-b` accept extra capture/log pairs and require
`--logs`; phase entries follow the original A/B/A order, then extra A runs,
then extra B runs. Length agreement does not prove that the fields cover the entire
payload. Correct log/capture pairing, device addresses, actual SDK settings,
and absence of drops must be checked separately. Test additional rates and
controlled settings before drawing conclusions.

## Third rate and tentative frequency field

A further sequence on 2026-12-06 requested 2 MHz, 1 MHz and 2 MHz, with the
same block settings as above. The SDK reported those rates, 10,000 samples,
8 V per channel and a 100 ms timeout. All commands succeeded; dumpcap
reported zero drops. Each new trace has 2,360 HS5 records, including 1,156
during start, and no truncated frames. Transfers were copied privately to
the Mac; independent hash comparison with Linux could not be completed because
the SSH host became unreachable.

Across all nine runs, positional metadata matches. The same three candidate
records are stable within each rate group and have three different selected
data patterns across 500 kHz, 1 MHz and 2 MHz. The eight-byte outgoing
submission at ordinal 2,276 occurs during start in every run. In its eight-byte
`usb.capdata` field, interpreting bytes at offsets 4–7 as a little-endian
unsigned 32-bit value and multiplying by 10 equals the SDK-reported sample
rate in Hz in all nine runs.

This is a **hypothesis**, not a confirmed command format: sample rate may
alter other settings, the observations cover only three rates and one block
configuration, and field-length agreement does not prove complete payload
coverage. The other two candidate records remain unexplained. Further controlled
rates and independent configuration changes are needed before implementing a
driver or assuming the same relationship for other models, modes or resolutions.

To recheck the hypothesis locally without printing USB bytes:

```bash
dir=hs5-usb-traces/block-exp-2egzpzWE
runs=()
for name in block-500khz block-500khz-a block-500khz-b \
            block-1mhz-a block-1mhz-b block-1mhz-control block-1mhz-control2 \
            block-2mhz-a block-2mhz-b; do
  runs+=(--run "$dir/$name.pcapng" "$dir/$name.log")
done
python3 research/usb_rate_hypothesis.py --bus 1 --device 8 "${runs[@]}"
```

The check rejects missing or unexpected metadata, incomplete selected fields,
or a record outside the marked start window. It reports mismatches and returns
a nonzero exit code if the tentative equality fails. Verify the capture/log
pairing, command and dumpcap exit codes, actual settings and reported drops
separately; the tool does not verify them.

Run its focused tests with:

```sh
python3 -m unittest discover -s tests/functional -p test_usb_trace_summary.py -v
python3 -m unittest discover -s tests/functional -p test_usb_trace_compare.py -v
python3 -m unittest discover -s tests/functional -p test_usb_rate_hypothesis.py -v
```

## Command layer (provisional, 2026-12-13)

Derived from SDK 1.5.7 sessions recorded on Linux (usbmon and
`research/libusb_record_preload.c`) and confirmed by replay on macOS. Opcode
meanings are hypotheses unless marked as used by the experimental driver.

**Transport.** After the FX2 firmware is loaded, the device has one alternate
setting with bulk EP `0x01`/`0x81` (commands), `0x02` (FPGA image), `0x04`
(generator data, presumably), `0x86` (samples) and `0x88` (memory reads and
one-byte events). A command is `[opcode, …]` on `0x01`; the reply on `0x81`
is `[opcode, status, data…]`, with status 0 meaning success.

| Opcode | Request | Reply / data | Meaning | Driver |
|---|---|---|---|---|
| `00` | 1 byte | 11 bytes | FX2 information | yes |
| `10` | `10` + length (u32 BE) | `10 00`, image on `0x02`, `10 00` | FPGA configuration | yes |
| `01` | `01 00 09` + length (u16 BE) | data on `0x88`, then `01 00` | memory read; region `0x09` = 8-byte header (`u32 LE` length at offset 4) and 2,504-byte information block, probably calibration | yes |
| `31` | 1 byte | `31 00` | initialization | yes |
| `11` | `11 00 reg count` | `11 00 data…` | FPGA register read; reg `0x08` = `0x47` | yes (magic) |
| `12` | `12 00 reg data…` | `12 00` | FPGA register write | no |
| `20` | `20 00 addr mode …` | `20 00 00 …` | I²C transaction (addresses `0x09`, `0x0a`, `0x1f`, `0x20`–`0x22`, `0x27`, `0x4c`, `0x70`); mode 0 write, 4 read | no |
| `24` | 18 or 33 bytes | 3 bytes | unknown (possibly SPI) | no |
| `05` | 63 bytes | `05 00`, then events `0x06`, `0x04` on `0x88` | arm acquisition | no |
| `03` | `03 ch` + offset (u32) + count (u32 LE, words) + `02` | `03 00`, then `count×2` bytes on `0x86` | read channel record; 11,024 words for a 10,000-sample record | no |
| `f6` | 1 byte | `f6 00` | after each channel read | no |
| `30` | 1 byte | `30 00` | close | yes |
| `08`, `09` | 1 byte | 2 bytes | seen only with the generator | no |

**Samples.** Each channel record is offset-binary 16-bit little-endian; the
10,000 samples start at word 809. 8 V range: 0.0002451 V/count, offset
−0.37 mV (fitted against the SDK with a 1 kHz sine, correlation 0.9999998).
Pre-trigger/framing words before 809 and after the record are not decoded.

**Timing.** Some configuration steps need settling time (the SDK pauses
~25 ms twice during configuration); without it the ADC data are corrupted.

## Acquisition and generator (decoded and implemented, 2026-12-14)

Derived by comparing SDK sessions that differ in one setting and validated
through the `tiepie-hs5` driver with the HS5's generator looped back to both
inputs (see [Project status](status.md)).

**Clock.** I²C `0x70` is a Silicon Labs Si5338. The SDK programs it twice
per configuration with the standard procedure: outputs off, LOL paused,
63-register map, soft reset, 25 ms wait, lock check (register 218), FCAL
copy (235–237 → 45–47), outputs on. The two passes differ only in
MultiSynth0 (registers `0x33`/`0x36`): about 500 MHz first, then the 100 MHz
ADC clock used for rates up to 100 MS/s. 200 and 500 MS/s use other Si5338
values, another ADC-core map (FPGA `0x84`–`0x8b`) and another serial word
(not implemented).

**Arm command** (`05 02 …`, 63 bytes):

| Bytes | Meaning |
|---|---|
| 2–5 | sample-clock divider n, rate = 100 MHz / (n + 1) |
| 10–13 | post-trigger samples + 20 |
| 19–35 | CH1 trigger block (17 bytes) |
| 36–52 | CH2 trigger block |
| 62 | `0f` for 12/14-bit, `1f` for 8-bit |

Trigger block: `0d 21 kind`, two u16 thresholds, two u16 levels (raw ADC
codes, little-endian), zeros. `kind` is `f0` rising (both thresholds level −
hysteresis), `0f` falling (level + hysteresis), `3c` either (one of each). A
disabled channel has `00 00 00` and `ff` × 8. The 16-bit mode sets FPGA
register `0x04` to 5 (averaging).

**Trigger timeout.** FPGA register `0x61`: automatic trigger after this many
samples; `0x80000000` waits forever.

**Record ring buffer.** For a record of N samples the ring has
W = N + 1024 words rounded up to a multiple of 4 (register `0x93` = 2 W
bytes, `0x5d` = W / 2); each channel read returns W words. After the
data-ready event, FPGA register `0x02` holds a pointer counting down from
2 W; bit 26 is set once it has wrapped. The trigger sample is at word
`(2 W − k − pointer) mod W`, k = 7 after a trigger event and 6 after the
automatic trigger. Register `0x01` names the source (`01` CH1, `10` CH2,
`00` automatic). Before the first wrap (bit 26 clear and pointer ≥ W) only
words from 24 on belong to this record, so the hardware can deliver fewer
pre-trigger samples than requested; the SDK fills the rest with zeros. No
hold-off field was found (arm bytes 14–17 and FPGA `0x69` have no effect).

**Front-end.** I²C `0x21`/`0x22` (CH1/CH2), register 2: bit 7 DC coupling,
attenuator `0x00`/`0x04`/`0x08` (×1, ×2, ×4) and decade `0x10`/`0x20`/`0x40`,
giving ranges 0.2, 0.4, 0.8, 2, 4, 8, 20, 40, 80 V. Written first with the
decade bits clear. I²C `0x09`/`0x0a`: offset DAC per range (calibration,
stable between sessions). Serial command `24 02 0f aa 00 cc 2c a b ac 00 00
6c c d ec 00 00`: two bit-reversed trim bytes per channel that follow the
board temperature by about one count. Samples: `V = (raw − 32769.5) ·
range / 32640` on every range, plus a gain correction of up to 1 % on the
20–80 V ranges. I²C `0x4c`: temperature sensor (1/256 °C).

**Generator.** FPGA register `0x47` is the generator control (`01`, `82` for
upload, `80` running). Upload: command `09`, the buffer on EP `0x04`, then
command `08`. Samples are 14-bit, left-aligned offset-binary, 16-bit
little-endian, played at 240 MHz / (d + 1) with d in register `0x49`;
registers `0x4d`/`0x51` hold the length and length − 1. Buffers shorter than
1024 samples do not play correctly, so short periods are repeated. I²C
`0x20` register 2 selects the output range (`06` 0.12 V, `05` 1.2 V, `04`
12 V peak, `07` DC) and register 3 switches the output with 150/50/50 ms
settling. I²C `0x1f` is a quad 12-bit DAC (`ch, value << 4`): channel 0
offset (`0x7fb` − 160 per volt), channel 1 amplitude (≈ 24,500 / 2,906 /
297 counts per peak volt on the three ranges), channels 2 and 3 trims. A
block write to Si5338 register `0x98` and writes to `0x3f` re-align the
generator clock. Stopping polls FPGA register `0x12`.

**Not decoded yet.** The information block (which looks encrypted or
compressed; it presumably holds the per-unit calibration) and the
interleaved 200/500 MS/s mode.
