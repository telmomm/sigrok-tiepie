Oscilloscope: Scope screen, generator control and record length

The oscilloscope tab had control views but no plot (a TODO in
`OscilloscopeTab`), and scopes with a built-in signal generator had no
controls for it (a TODO in `viewhelper.cpp`). This series adds both. It
was developed with the new libsigrok `tiepie-hs5` driver (pull request:
<link>), but it only uses generic config keys and frames.

## Commits

1. **Add the DutyCycle and LimitSamples config keys.**
   `SR_CONF_DUTY_CYCLE` (percent) and `SR_CONF_LIMIT_SAMPLES` (record
   length). The (min, max) list of the record length is used as the
   limits of a spin box. Both keys are also exported to SmuScript.
2. **Scope control views: Show the controls a device has.**
   - The vertical, horizontal and trigger views add rows only for keys
     the device has, instead of empty disabled widgets.
   - The horizontal view also serves scopes without a timebase: a
     sample rate selector and a record length spin box.
   - A 0..1 `HorizTriggerPos` is labelled as the pre-trigger fraction.
3. **Add a control view for built-in signal generators.**
   `GeneratorControlView` shows output on/off, waveform, frequency,
   amplitude, offset and duty cycle.
4. **Oscilloscope: Continuous frames and a scope screen.**
   - `ScopePlotView` (Qwt) shows the latest frame of each channel
     against the time from the trigger.
   - Run / Single / Stop, and autoscale (otherwise the voltage axis
     follows VDiv).
   - Markers for the trigger point and the trigger level.
   - Vpp, mean, RMS and frequency per channel.
   - Min/max decimation for records of millions of samples.
   - `OscilloscopeDevice` sets `LIMIT_FRAMES` to 0 (continuous) where the
     driver allows it. It keeps only the latest frame and its trigger
     position, instead of appending every frame to the time signals, so
     memory use stays constant.

## Testing

- macOS 26 (Apple Silicon) with a TiePie Handyscope HS5, generator looped
  back to both inputs:
  - A triggered 2 kHz triangle shows a stable trace at about 28 frames/s,
    with the measurements matching the generator settings.
  - Changes to the range, record length, trigger and generator apply
    while running.
- Builds with Qt 5.15 and with Qt 6.8 (with `-Werror`). `smuview-test`
  passes: 126 test cases.

## Open points

- The scope screen isn't saved in the settings yet, so the oscilloscope
  tab always opens with the default layout. I'd welcome advice on how you
  would like this hooked into `restore_settings()`.
- Only frame-based scope drivers were tested. Without frames, the device
  falls back to the time signals as before.
