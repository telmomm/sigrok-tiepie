# Changelog

All notable changes to this project are documented here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses
[Semantic Versioning](https://semver.org/) for releases.

## [Unreleased]

### Added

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
