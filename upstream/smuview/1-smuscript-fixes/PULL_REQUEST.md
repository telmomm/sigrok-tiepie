SmuScript: Fix string config values and update the controls

Two fixes for `Configurable.set_config()` in SmuScript:

1. **String values were rejected by drivers.** The `str` overload passed
   a `std::string`, which glibmm turns into a bytestring variant (`ay`).
   libsigrok expects `s`, so for example:

       conf.set_config(smuview.ConfigKey.TriggerSource, "CH1")

   failed with `Wrong variant type for key 'Trigger source': expected 's',
   got 'ay'`. It now uses `Glib::ustring`, as
   `StringProperty::change_value()` already does.

2. **The controls didn't follow a value set from a script.** The new value
   reached the device, but the widgets of the device tab kept showing the
   old one. After `set_config()`, the property now emits `value_changed()`
   with the value read back from the device, and the widgets follow that
   signal.

Tested on macOS with a TiePie Handyscope HS5. The script sets the trigger
source, the generator waveform, frequency, amplitude and output, and both
the device and the controls follow. Builds with Qt 5 and with Qt 6 (with
`-Werror`), and `smuview-test` passes.
