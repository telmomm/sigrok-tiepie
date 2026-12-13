# Contributing to sigrok-tiepie

Thanks for your interest! This project develops a `libsigrok` driver for the
TiePie Handyscope HS5 with the aim of merging it into upstream sigrok.
Contributions of code, documentation, test reports and hardware evidence are
welcome.

By participating you agree to follow the [Code of Conduct](CODE_OF_CONDUCT.md).

## Ways to help

- **Test on your hardware** and open an issue with the
  [hardware report](https://github.com/telmomm/sigrok-tiepie/issues/new?template=hardware_report.yml)
  template: model, platform, `hs5-usb-probe` output, `sigrok-cli -l 5` log.
- **Other TiePie models**: descriptor output and, if you are willing, USB
  recordings made with `research/libusb_record_preload.c`. Recordings contain
  raw USB data; **send them privately**, never attach them to a public issue.
- **Protocol decoding** of acquisition settings (ranges, sample rates,
  trigger); see [docs/USB_PROTOCOL.md](docs/USB_PROTOCOL.md).
- **Documentation** fixes and translations.

## Ground rules

1. **No proprietary material.** Never commit TiePie SDK files, firmware
   images (`*.fw`, FPGA images), raw USB captures (`*.pcapng`, `*.usbrec`,
   `*.replay`) or serial numbers. `.gitignore` covers the usual paths; check
   `git status` before committing.
2. **Evidence before claims.** A protocol field is a hypothesis until a replay
   or the driver proves it on hardware. Record what was run, on which device
   and platform, and the result, in `research/` or the relevant phase record.
3. **Expose only proven behaviour.** The driver must not advertise a setting
   that has not been verified on the instrument.
4. **Upstream style.** Driver code follows
   [libsigrok's coding style](https://sigrok.org/wiki/Developers): tabs, 80
   columns where practical, `sr_err`/`sr_dbg` logging, `SR_PRIV` internals.

## Development setup

```sh
# macOS
brew install automake autoconf-archive libtool pkgconf glib libzip libusb
# Debian/Ubuntu
sudo apt install build-essential autoconf autoconf-archive automake libtool \
  pkg-config libglib2.0-dev libzip-dev libusb-1.0-0-dev

driver/build.sh        # libsigrok + sigrok-cli with the driver, into build/prefix
python3 -m unittest discover -s tests/functional -p 'test_*.py' -v
make -C examples/macos # macOS only
```

On macOS with the Command Line Tools 27 SDK, linking can fail; set
`SDKROOT=/Library/Developer/CommandLineTools/SDKs/MacOSX15.4.sdk`.

## Changing the driver

The driver lives as a patch series in [`driver/libsigrok/`](driver/libsigrok/)
against the commit pinned in [`driver/UPSTREAM`](driver/UPSTREAM):

```sh
driver/build.sh
cd build/ci/libsigrok
git switch -c my-change
# edit src/hardware/tiepie-hs5/*, rebuild with make && make install, test
git commit -s
rm ../../../driver/libsigrok/*.patch
git format-patch -o ../../../driver/libsigrok "$(. ../../../driver/UPSTREAM; echo $LIBSIGROK_COMMIT)"
```

Commit the regenerated patches in this repository together with any
documentation or evidence for the change.

## Pull requests

- Keep each pull request focused; explain what was tested and on which
  hardware/platform.
- CI must pass (Python tests, macOS tools, driver build on macOS and Linux).
- Update `CHANGELOG.md` under *Unreleased* for user-visible changes.
- Use clear commit messages; driver commits use the `tiepie-hs5: ` prefix as
  upstream sigrok does.

## Licensing of contributions

All contributions are accepted under the
[GPL-3.0-or-later](LICENSE), the license of libsigrok. Sign off your commits
(`git commit -s`) to certify that you have the right to submit them under
that license ([Developer Certificate of Origin](https://developercertificate.org/)).

## Reporting security issues

See [SECURITY.md](SECURITY.md).
