# Linux SDK probe

The probe reports the `libtiepie-hw` version, then enumerates TiePie devices and
reports each device name, serial number and SDK product ID, whether its
oscilloscope function can be opened, its analog channel count, and its supported
block/stream measurement modes. It does not configure or start an acquisition.

Build on a Linux system with the TiePie SDK installed:

```sh
make
./hs5-sdk-probe
```

For a discovery-only SDK experiment, use `./hs5-sdk-probe --list-only`. This
prints names and serial numbers without explicitly opening an oscilloscope or
querying its capabilities. SDK initialization and discovery may still
communicate with the USB device; this is not a USB-passive operation.

For an experimental two-channel block capture, first identify the HS5 by its
name and serial number from the probe. Connect a signal within the instrument
and probe ratings, then explicitly select that serial number:

```sh
./hs5-sdk-block SERIAL_NUMBER > capture.csv
```

The capture requests two DC-coupled channels at 8 V range, 1 MHz and 10,000
samples, with zero pre-trigger samples and a 100 ms trigger timeout. The SDK
may adjust settings; the actual sample rate, record length, channel ranges and
trigger timeout are reported on stderr. Existing trigger-source settings are
not reset, so the trigger timeout provides an automatic trigger if no source
fires. The program
waits at most approximately 10 seconds for data and writes sample indices and
channel voltages to CSV on stdout. It rejects incomplete captures. Redirect
stderr separately if a permanent record of the actual settings is needed.
Check the exit status before using the CSV: shell redirection may leave an empty
or incomplete file on failure. Serial numbers and measurements may be sensitive;
review them before sharing.

For a controlled sample-rate experiment, `--sample-rate HZ` overrides the
default 1 MHz request. `--mark-start` writes realtime begin/end markers around
the SDK start call to stderr, along with the requested rate. For example:

```sh
./hs5-sdk-block SERIAL_NUMBER --sample-rate 500000 --mark-start > capture.csv 2> capture.log
```

The reported actual rate may differ. These options still configure and start
an acquisition; settings are not restored, and changing the rate can affect
other oscilloscope settings. They do not enable the generator unless `--awg`
is also explicitly supplied. See the [capture guide](../../docs/LINUX_USB_CAPTURE.md#comparación-del-inicio-de-adquisición)
for a repeatable comparison and marker limitations. The new options have been
run on the user's HS5-530XM.

For an HS5 loopback test, connect the generator output to CH1 using an
appropriate cable, with no other circuit attached that must not receive the
signal. Check the instrument and connected equipment ratings and ground
connections. Explicitly enable the optional generator test:

```sh
./hs5-sdk-block SERIAL_NUMBER --awg > capture.csv 2> capture.log
```

This requests a continuous sine wave at 1 kHz, 0.5 V peak (1 Vpp), zero
offset, and verifies the SDK-reported settings before enabling the output.
It only accepts a device identified by the SDK as an HS5. The program attempts
to disable the output on completion, errors, Ctrl-C and SIGTERM; failure to
disable is reported and returns an error. It cannot guarantee shutdown after
forced termination, disconnection or power loss. The generator's prior settings
are not restored, and any existing generation may be stopped. Without
`--awg`, the generator is not opened or enabled.

For a non-standard SDK installation, set `TIEPIE_PREFIX`, or override
`TIEPIE_INCLUDE_DIR` and `TIEPIE_LIB_DIR`. The official package must match the
host architecture and provide the runtime libraries.

`hs5-sdk-experiment` opens a selected HS5 oscilloscope and performs exactly
one marked SDK operation: `get-rate`, `set-rate HZ`, `get-range`, or
`set-range VOLTS`. Range operations address CH1. The requested and returned
values, SDK status and realtime timestamps are written to stderr. Setters can
change other settings, including trigger settings, and do not restore previous
values. It does not open the generator or start an acquisition. See the
[USB capture guide](../../docs/LINUX_USB_CAPTURE.md#experimentos-aislados-con-marcadores)
for the procedure and limitations.

These programs target the Linux SDK only. The official SDK packages inspected
for this project are not native macOS libraries. The user has run the probe
against an HS5-530XM on Linux, and reports a successful block capture with the
AWG option. The full waveform, voltages and timing must be validated before
relying on them. The marked read and write experiments have also been run on
the user's HS5-530XM; see the [USB observations](../../docs/USB_PROTOCOL.md#marked-configuration-experiments).

The block program's error handling and CSV output can be tested without
hardware or SDK binaries using the official SDK header and a simulated SDK:

```sh
TIEPIE_INCLUDE_DIR=/path/to/sdk/include sh tests/functional/test_sdk_block.sh
TIEPIE_INCLUDE_DIR=/path/to/sdk/include sh tests/functional/test_sdk_probe.sh
TIEPIE_INCLUDE_DIR=/path/to/sdk/include sh tests/functional/test_sdk_experiment.sh
```

Run this command from the repository root. Mock tests do not validate actual
device behavior.

## Parameter sweeps for protocol decoding

`hs5-sdk-sweep` runs one block acquisition with every setting given as
`key=value` (rate, length, pre-trigger, resolution, ranges, coupling,
trigger source/kind/level/hysteresis, timeout, and generator waveform,
frequency, amplitude, offset, symmetry). It uses the first HS5 found and
never prints its serial number. `hs5-sdk-sweep info` lists the ranges,
resolutions and limits that the SDK reports.

`hs5_sdk_sweep.sh OUTDIR [GROUP...]` records one SDK session per variant
with the root-free recorder (`research/libusb_record_preload.c`, built as
`libusb_record_preload.so`). Each variant changes one setting from the
baseline: 1 MS/s, 10,000 samples, 8 V DC, 0.1 s timeout, generator 1 kHz
1 Vpp sine. Groups: `info range coupling length pre res rate trigger awg`.

```sh
make hs5-sdk-sweep
./hs5_sdk_sweep.sh ~/hs5-sweep            # all groups, a few minutes
./hs5_sdk_sweep.sh ~/hs5-sweep trigger     # one group
```

The generator output must be looped back to CH1 and CH2; the generator is
switched off at the end of every run. Recordings (`*.usbrec`) are private
USB data: keep them out of the repository.
