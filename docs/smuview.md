# SmuView for TiePie

[SmuView](https://github.com/knarfS/smuview) is a sigrok GUI for power
supplies, loads, meters and scopes. Stock SmuView opens oscilloscopes but has
no scope screen and no generator controls. This repository adds both as a
patch series (`smuview/patches`), so the HS5 can be used from a window on
macOS:

- **Scope screen** with the latest record of CH1 and CH2. Time runs from the
  trigger, and the voltage axis follows the input range (or autoscales).
  The trigger point and level are marked.
- **Run / Single / Stop**: free-running display, one triggered record, or a
  frozen screen.
- **Measurements** per channel: Vpp, mean, RMS and frequency.
- **Controls**: sample rate and record length; trigger source, slope, level
  and pre-trigger; range (V/div) and coupling per channel.
- **Generator**: output on/off, waveform, frequency, amplitude (Vpp), offset
  and duty cycle. Changes are applied while the scope keeps running.

## Install on macOS

The [releases](https://github.com/telmomm/sigrok-tiepie/releases) include
`SmuView-<version>-tiepie-arm64.dmg` (Apple Silicon). It holds a
self-contained SmuView.app with libsigrok and Python, but no TiePie
firmware.

1. Open the DMG and drag **SmuView** to **Applications**.
2. Extract the two firmware images (see [firmware](firmware.md)) and put
   them in `~/.local/share/sigrok-firmware`:

    ```sh
    mkdir -p ~/.local/share/sigrok-firmware
    cp tiepie-hs5-fx2.fw tiepie-hs5-fpga.bin ~/.local/share/sigrok-firmware/
    ```

3. The app is signed ad hoc, not by an identified developer, so macOS
   blocks it the first time. Right-click SmuView.app → **Open**, or allow it
   in **System Settings → Privacy & Security**. Alternatively run
   `xattr -dr com.apple.quarantine /Applications/SmuView.app`.
4. Connect the HS5 and start SmuView. Opened without options, it looks for
   an HS5 (`-d tiepie-hs5`). Without one, it shows the welcome tab, and
   other devices can be added from there.

The installer is built with `smuview/macos/build_dmg.sh` (also run by CI
for releases). The script uses SmuView's own macOS packaging: Python from
python.org as an embedded framework, `macdeployqt` and ad-hoc signing. It
copies libraries that `macdeployqt` misses, and fails if the app still
refers to a library outside the bundle.

## Build from source

The build needs the dependencies of the driver (see
[getting started](getting-started.md)) plus the SmuView ones. On macOS with
Homebrew:

```sh
brew install automake autoconf-archive libtool pkgconf glib libzip libusb \
  glibmm@2.66 libsigc++@2 cmake qt@5 qwt-qt5 boost python@3.12
smuview/build.sh            # installs into build/smuview-prefix
```

`smuview/build.sh` clones libsigrok and SmuView at the commits pinned in
`driver/UPSTREAM` and `smuview/UPSTREAM`, applies `driver/libsigrok/*.patch`
and `smuview/patches/*.patch`, and builds libsigrok with its C++ bindings
(SmuView needs them), then SmuView. It does not touch `build/prefix` from
`driver/build.sh`.

!!! note "macOS toolchain"
    If linking fails with `unknown architecture` from the newest Command Line
    Tools SDK, run the build with an older SDK, for example
    `SDKROOT=/Library/Developer/CommandLineTools/SDKs/MacOSX15.4.sdk smuview/build.sh`.
    Some Command Line Tools also ship an incomplete C++ header directory
    (`'type_traits' file not found`). The script detects this and uses the
    SDK's headers instead.

## Run

Put the two firmware images in `build/firmware` or set `SIGROK_FIRMWARE_DIR`
(see [firmware](firmware.md)), connect the HS5 and run:

```sh
smuview/run.sh
```

This opens the first HS5 found (`-D -d tiepie-hs5`). Other SmuView options are
passed through. For example, `smuview/run.sh -d tiepie-hs5 -l 4` gives
libsigrok debug output.

The window has one tab for the device:

| Area | Controls |
|---|---|
| Scope | Run, Single, Stop, Autoscale Y; frame number, record length, sample rate and frames per second; measurements under the plot |
| Trigger Control | Source (`none`, `CH1`, `CH2`), slope (`r`, `f`, `e`), level in volts, pre-trigger as a fraction of the record (0–1) |
| Horizontal Control | Sample rate (1 kS/s – 100 MS/s), record length (16 – 16,000,000 samples) |
| Generator | Output, waveform (sine, square, triangle, ramp-up, ramp-down, DC, noise), frequency, amplitude, offset, duty cycle |
| Vertical Control CH1/CH2 | V/div (range = 4 div, 0.2 – 80 V), coupling (DC/AC) |

With the trigger source set to `none`, the scope shows free-running records.
With a source set, it waits for the trigger and shows the time from the
trigger point.

## How it works

SmuView keeps one sigrok session running for as long as a device is open, and
sets options while it runs. To support that:

- The tab sets `limit_frames = 0`, so the driver produces records until the
  device is closed. The scope device keeps only the latest record and its
  trigger position. Unlike SmuView's other devices, it does not append every
  sample to the time signals, so memory stays constant.
- The `tiepie-hs5` driver applies changes to the range, coupling and
  generator in its own thread, before arming the next record. A setting
  changed while the scope waits for a trigger re-arms it with the new
  settings. Each record uses the settings it was armed with.
- The driver lists minimum, maximum and step for its numeric options, so the
  spin boxes have the right limits.

## Scripting

SmuScript (SmuView's Python console) can set the same options, and the
controls follow the changes:

```python
import smuview

hs5 = list(Session.devices().values())[0]
conf = hs5.configurables()[""]
conf.set_config(smuview.ConfigKey.PatternMode, "triangle")
conf.set_config(smuview.ConfigKey.OutputFrequency, 2000.0)
conf.set_config(smuview.ConfigKey.Amplitude, 2.0)       # Vpp
conf.set_config(smuview.ConfigKey.Enabled, True)        # generator output
conf.set_config(smuview.ConfigKey.TriggerSource, "CH1")
conf.set_config(smuview.ConfigKey.HorizTriggerPos, 0.25)
```

Run it at start-up with `smuview/run.sh -D -d tiepie-hs5 -s script.py`.

## Limitations

- **SmuView layout**: the scope screen is not saved in SmuView's settings, so
  the tab always opens with the default layout.
- **Pre-trigger**: right after arming, the HS5 can trigger before the
  pre-trigger part of the record is filled, as with TiePie's SDK. The screen
  keeps the configured time window, and the part before the first valid
  sample stays empty.
- **Other drivers**: the scope screen works with any sigrok scope driver that
  sends frames. The `tiepie-sdk` driver (Linux, Windows) is untested with
  SmuView.
