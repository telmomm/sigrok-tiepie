# Changelog

All notable changes to this project are documented here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses
[Semantic Versioning](https://semver.org/) for releases.

## [Unreleased]

### Added

- macOS installer for SmuView (`smuview/macos/build_dmg.sh`, also built by
  CI for releases): self-contained `SmuView-…-tiepie-arm64.dmg` with
  libsigrok and Python, without firmware; opens the HS5 when started from
  Finder.
- `upstream/`: patch series and pull request texts for libsigrok
  (`tiepie-hs5` only), sigrok-util (`sigrok-fwextract-tiepie-hs5`) and
  SmuView.
- SmuView for TiePie (`smuview/`): patches for SmuView with a scope screen
  (latest record of each channel against the time from the trigger,
  Run / Single / Stop, autoscale, Vpp / mean / RMS / frequency), a generator
  control view, sample rate and record length controls, and the
  `DutyCycle` and `LimitSamples` config keys; SmuScript string options now
  reach the driver and update the controls; `smuview/build.sh` and
  `smuview/run.sh`. Tested on macOS with the HS5.
- `tiepie-hs5`: settings changed during a running acquisition (range,
  coupling, generator, trigger, record length) are applied before the next
  record; the numeric options list their limits.
- `tiepie-hs5`: two-channel block acquisition scaled to volts at 100 MHz / n
  (1 kS/s – 100 MS/s); ranges 0.2 – 80 V and AC/DC coupling per channel;
  record length 16 – 16,000,000 samples; edge trigger (rising, falling,
  either) on CH1/CH2 with level and pre-trigger, trigger marker in the
  stream. Validated on Linux and macOS against TiePie's SDK.
- `tiepie-hs5`: built-in generator: sine, square, triangle, ramps, DC and
  noise; 0.01 Hz – 30 MHz; amplitude up to 24 Vpp, offset ±12 V, duty cycle.
- `tiepie-sdk`: new driver for any TiePie instrument through `libtiepie-hw`,
  loaded at run time (Linux, Windows): ranges, coupling, sample rate, record
  length, pre-trigger, edge trigger with marker, generator. Tested with an
  HS5 on Linux.
- `examples/linux/hs5_sdk_sweep.{c,sh}`: recorded SDK parameter sweeps for
  protocol decoding.

- `tiepie-hs5` libsigrok driver (patch series in `driver/`): FX2 firmware
  upload from a cold start, renumeration wait, FPGA configuration, device
  information block, FPGA magic check, clean close; channels CH1 and CH2.
  Acquisition is not implemented yet.
- `driver/build.sh` and CI building libsigrok + sigrok-cli on macOS and Linux;
  pre-releases on `v*` tags (without firmware).
- Firmware extraction from TiePie's Linux SDK
  (`research/tiepie_sdk_fw_extract.py`).
- macOS tools: FX2 firmware loader, descriptor probe with firmware state,
  replay with event waits, SDK pacing and sample dump.
- Root-free libusb recorder for the SDK (`research/libusb_record_preload.c`)
  and converter to replay files.
- Documentation site (GitHub Pages), contribution guidelines, code of conduct
  and security policy.

### Findings

- The HS5 is a Cypress EZ-USB FX2 device requiring host-loaded firmware; this
  resolved the earlier macOS "alternate setting" blocker.
- Known-signal accuracy on macOS (replay) within 0.1 % (CH1) and 0.5 % (CH2)
  of the SDK; sample format and scaling confirmed.
