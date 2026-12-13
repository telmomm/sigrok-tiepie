# First HS5 block acquisition on native macOS — 2026-12-13

**Result:** the HS5-530XM was initialized from the FX2 bootloader state and
completed recorded block acquisitions on native macOS with `libusb`, without
any TiePie software running. Decoded samples match the Linux reference
statistics at 500 kHz, 1 MHz and 2 MHz. This is a **replay**, not a driver.

## Setup

- Host: user's Apple Silicon Mac, HS5 behind the user's USB-C hub
  (high speed), Homebrew `libusb` 1.0.29, tools built with
  `SDKROOT=…/MacOSX15.4.sdk`.
- Firmware images extracted from the public `libtiepie-1.5.7.debian_bookworm_x86_64.tar.gz`
  (SHA-256 `f73d831f…bc05`, the published SDK 1.5.7 Linux package) with
  `research/tiepie_sdk_fw_extract.py`, at the user's explicit request and
  under the TiePie permission the user reports. Nothing from the SDK was
  executed. Images stay outside the repository:

  | Image | Library offset (zlib) | Length | SHA-256 |
  |---|---|---:|---|
  | FX2 RAM image (flat) | `0x1e72a9` | 10,162 | `e8bb31fa9ba6776a6694bf3997ae60bb2ab989df1df53f9016a64e0b036ec796` |
  | FPGA payload (EP `0x02`) | `0x1c2b40` | 230,913 | `30ce21123222823f86f24d918b40b0192498a12446b9bf9bddef38f93d9558d1` |

- The FPGA image is byte-identical to the 230,913-byte `0x02` OUT in the
  Linux traces `block-1mhz-a` and `block-2mhz-b`.
- The FX2 image is the only one of seven FX2 images in the library whose RAM
  contains the HS5 device descriptor seen on Linux.
- The inputs had no deliberate signal (same as the Linux reference runs).

## Steps and observations

1. `hs5-usb-probe`: `fx2-bootloader`, 171-byte configuration, no strings.
2. `hs5-fx2-load tiepie-hs5-fx2.fw`: renumerated after ~1.9 s as
   `"TiePie engineering"` / `"Handyscope HS5"`, 60-byte configuration,
   alternate 0 with six bulk endpoints.
3. `hs5-usb-replay` of the private export of `block-1mhz-a.pcapng`:

   | Replay variant | Result |
   |---|---|
   | Original replay (no event wait, no pacing) | 1,176 transfers OK, but the second `0x88` event timed out after 5 s; `0x86` data constant (`0x7f04`/`0x8004`) after 512 words |
   | Waiting for `0x88` events as the SDK does | both events arrive (`0x06`, then `0x04` ~10 ms later); data varies but is invalid (complementary bit patterns, full-scale swings) |
   | Plus the SDK's idle gaps before bulk submissions | **valid data**, see below; ~1.6 s per run |

4. Decoded with the provisional framing (`usb_trace_decode.py`: offset-binary
   16-bit, 10,000 samples from word 809), scaled with the fit of the Linux
   trace against its SDK CSV:

   | Trace replayed | Packet | Linux mean / Vpp / AC rms | macOS mean / Vpp / AC rms |
   |---|---|---|---|
   | 1 MHz | 0 | +1.5 mV / 74.1 mV / 9.3 mV | +2.6 mV / 73.1 mV / 9.5 mV |
   | 1 MHz | 1 | +3.8 mV / 46.8 mV / 5.4 mV | +0.7 mV / 45.0 mV / 5.4 mV |
   | 500 kHz | 0 / 1 | −1.1 / +1.5 mV mean | −1.0 / +1.5 mV mean |
   | 2 MHz | 0 / 1 | +0.1 / +0.6 mV mean | +0.1 / +0.6 mV mean |

   Five consecutive replays (1 MHz ×3, 500 kHz, 2 MHz) all succeeded without
   reloading firmware or reconnecting.

## Protocol facts established by this test

- The FX2 8051 firmware must be loaded by the host after every power-up
  (vendor request `0xa0`, `CPUCS` at `0xe600`); the device then renumerates.
- After that the host claims interface 0 in alternate 0; no `SET_INTERFACE`.
- Endpoint `0x88` carries asynchronous one-byte **events** (and an 8-byte and a
  2,504-byte read during initialization). The SDK blocks on them: after the
  start command the first event (`0x06`) arrives, then `0x04` before the data
  can be read from `0x86`.
- Some commands need settling time: replaying without the SDK's idle gaps
  produced corrupted ADC data.

## Not established

- ~~Accuracy with a known signal~~ — done later the same day, see below.
- The meaning of individual commands; the replay is still a recording.
- Behaviour after unplug/replug on macOS beyond the single cold load done here.

## Known-signal accuracy test (same day, later)

**Result:** with the HS5's own generator cabled to CH1 and CH2 (1 kHz sine,
1 Vpp, 0 V offset), the macOS replay reproduces the SDK's measurements once
the instrument has warmed up.

### Reference on Linux without root

`sudo` was not available on the Linux host, so usbmon could not be used.
`research/libusb_record_preload.c` (an `LD_PRELOAD` recorder of every libusb
transfer, payloads included, private mode-0600 output) was built there and
wrapped `hs5-sdk-block SERIAL --awg`. `research/libusb_record_to_replay.py`
converts the recording into the same replay format.

Cross-check against usbmon, using a recorder run without AWG and the
`block-1mhz-a` usbmon export: both have 1,176 transfers with the same kind,
endpoint and lengths in every position, the same 4 event waits, and identical
payloads in 1,171 records. The 5 differences are the two data packets, two short
`0x81` replies and one 18-byte `0x01` command. Derived idle delays agree
within ±2 ms. With AWG the session has 1,313 transfers, including one bulk
OUT on `0x04` (presumably the generator waveform).

Linux SDK reference (`hs5-sdk-block --awg`, two runs):

| | CH1 | CH2 |
|---|---|---|
| frequency | 999.96–999.98 Hz | 999.98–1000.00 Hz |
| AC rms | 0.3522–0.3524 V | 0.3519 V |
| mean | +0.9 / +1.0 mV | +2.8 / +3.1 mV |
| phase CH2−CH1 | | −0.03…+0.03° |

### Sample format confirmed with a real signal

Decoding the recorded Linux `0x86` packets (packet 0 = CH1, packet 1 = CH2,
offset-binary 16-bit from word 809) and fitting against the SDK CSV of the
same run gives correlation **0.9999998**, scale **0.0002451 V/count** (CH1)
and 0.0002450 (CH2), offset −0.37 mV, maximum error 0.37–0.45 mV. Both AWG
runs give the same values. The noise-only estimate used earlier (0.000253) was
imprecise.

### macOS replay

The HS5 was moved to the Mac with the cabling unchanged. It powered up in the
FX2 bootloader state, `hs5-fx2-load` renumerated it in ~1.8 s, and the AWG
replay (1,313 transfers, events `0x06`/`0x04`) completed every time.
The samples were scaled with the Linux fit above.

| Phase | Runs | CH1 rms | CH2 rms | phase CH2−CH1 | frequency |
|---|---:|---|---|---|---|
| First ~10 min after power-up | 6 | 0.3520–0.3522 V | **0.3412–0.3423 V (−2.8 %)** | **−1.0…−1.1°** | 999.97–1000.01 Hz |
| After that | 9 | 0.3520–0.3525 V | 0.3502–0.3518 V | −0.19…0.00° | 999.98–1000.01 Hz |

The CH2 deviation went away without any change to the commands. Run
with `HS5_REPLAY_DELAY_SCALE=4` and `10`, longer delays gave the same
values as the normal timing run straight after them. A warm-up or input-relay
settling transient after power-up is the most likely explanation; it is not
proven. The Linux reference was taken on an instrument that had been powered
for a long time. A later driver test should compare both platforms from a cold
start.

### Conclusion

On native macOS, without TiePie software, the HS5-530XM acquired a known signal
on both channels within 0.1 % (CH1) and 0.5 % (CH2) of the SDK's rms values,
at the same frequency, with no measurable inter-channel phase error once warm.
This proves the macOS transport and its accuracy. What remains
is replacing the recorded replay with a decoded, parameterized command
sequence.
