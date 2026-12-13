# Project status

**Experimental.** Last updated 2026-12-13.

| Feature | Status |
|---|---|
| Detection, firmware upload after power-up | ✅ Works (macOS) |
| Open / initialize / close, repeated and after replugging | ✅ Works (macOS) |
| Channels CH1, CH2 | ✅ Listed |
| Block acquisition, both channels, scaled to volts | ⏳ Next step |
| Ranges, sample rates, record length, trigger | ⏳ Planned |
| PulseView capture | ⏳ Needs acquisition |
| Linux | 🟡 Builds in CI, not yet run on hardware |
| Function generator | ❌ [Not supported](generator.md) |
| Other TiePie models | ❌ [Not supported](hardware-support.md) |
| Upstream sigrok submission | ⏳ After acquisition is stable |

## Evidence so far

- On macOS, a recorded SDK acquisition replayed with the project's own
  tools measures a 1 kHz, 1 Vpp sine within **0.1 % (CH1)** and **0.5 %
  (CH2)** rms of TiePie's SDK, with phase error ≤ 0.2° and frequency
  1000.00 ± 0.02 Hz.
- Through `sigrok-cli`, the driver brings the HS5 from power-up to
  initialized in about 2.7 s; ten consecutive open/close cycles left the
  device fully usable.

## Known limitations

- Acquisition settings (the 63-byte arm command) are only partly
  understood, so the first acquisition support will expose a small, tested set
  of rates and ranges.
- The serial number is not reported yet.
- Only SDK 1.5.7 firmware is supported.
