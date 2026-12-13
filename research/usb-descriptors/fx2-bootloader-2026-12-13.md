# HS5 descriptor states: FX2 bootloader vs. running firmware — 2026-12-13

**Status:** Confirmed (2026-12-13). The HS5 FX2 image extracted from SDK 1.5.7
was loaded on macOS; the HS5 renumerated with the Linux descriptor and
completed block acquisitions. See
[the macOS acquisition record](../acquisition-tests/macos-replay-2026-12-13.md).
The Linux cold-plug capture is no longer required, but remains a useful
cross-check of the exact SDK load sequence.

## Observation

The HS5 presents **two different configuration descriptors** with the same
VID/PID `0e36:001b` and `bcdDevice 0000`.

| | macOS, freshly connected (2026-12-06 probe) | Linux, in every usbmon trace |
|---|---|---|
| Configuration `wTotalLength` | 171 bytes (9 + 4×9 + 18×7) | **60 bytes** (9 + 9 + 6×7) |
| Alternate settings | 4 | **1** |
| Alternate 0 | **no endpoints** | **six bulk endpoints**, 512 bytes |
| Alternates 1–3 | bulk / interrupt / isochronous on EP1 OUT/IN, EP2, EP4, EP6, EP8 | absent |
| String descriptors | none (no product name in IORegistry) | `iManufacturer=1`, `iProduct=2` |

The Linux values come from the `GET_DESCRIPTOR` completions at the start of
`02-apertura.pcapng` (device descriptor
`12 01 00 02 00 00 00 40 36 0e 1b 00 00 00 01 02 00 01`; configuration
`09 02 3c 00 01 01 00 80 fa`, then one interface with `bAlternateSetting 0`
and `bNumEndpoints 6`). The same 60-byte configuration appears in all Linux
traces checked (`01-listado`, `02-apertura`, `04-bloque-repetido`,
`block-1mhz-a`).

## macOS confirmation — 2026-12-13

With the HS5 connected to the user's Mac (Apple Silicon, via the USB hub),
`examples/macos/hs5-usb-probe` reported:

```text
TiePie USB device: VID=0e36 PID=001b bcdDevice=0000 bcdUSB=0200 speed=high configurations=1
  Device class=ff subclass=ff protocol=ff max_packet0=64
  Manufacturer: (none)
  Product: (none)
  Serial: (none)
  Firmware state: fx2-bootloader (no firmware loaded; upload required)
  Configuration value=1 interfaces=1 total_length=171
```

The endpoint list matched the 2026-12-06 observation. Device class
`ff/ff/ff` with no strings is the FX2 default device descriptor.

A throwaway test program (not committed) then used the FX2 built-in `0xa0`
request on the same device:

- `CPUCS=1` write accepted (1 byte).
- 16-byte read of RAM at `0x3f00`, 16-byte pattern write, readback: **match**.
  The original 16 bytes were written back afterwards. No RAM contents were
  printed.
- Host reads of `0xe600` returned `0xfc` both before and after writing 1, so
  CPUCS readback through `0xa0` is not a usable state indicator.

The FX2 RAM loader therefore works on macOS through the hub. What remains
unconfirmed is only the content and placement of TiePie's firmware, which
needs the Linux cold-plug capture. The device was left with the 8051 held in
reset; unplugging it restores the power-on state.

## Interpretation

The macOS descriptor is the **Cypress EZ-USB FX2(LP) default descriptor**:
alternate 0 zero-bandwidth, alternates 1/2/3 with EP1 OUT/IN plus EP2/EP4 OUT
and EP6/EP8 IN as bulk, interrupt and isochronous, no strings. An FX2 presents
it when its boot EEPROM only supplies VID/PID/DID ("C0 load") and no 8051
firmware is running.

The vendor request `0xa0` with `wValue 0xe600` is the standard FX2
firmware-load request writing the `CPUCS` register: value 1 holds the 8051 in
reset, value 0 releases it. A loader writes RAM with further `0xa0` requests
between those two writes; the firmware then renumerates with its own
descriptor.

Therefore:

- On Linux the HS5 had already been given firmware by an earlier SDK run (not
  captured). The SDK's `CPUCS` 1→0 pulse seen in every trace only restarts the
  RAM-resident firmware. Alternate 0 really has the six endpoints; Linux
  `usbfs` is **not** accepting non-conforming endpoint use, and sysfs reporting
  alternate 0 is correct.
- On macOS no firmware had been loaded. The replay pulsed `CPUCS` with no RAM
  writes, selected the FX2 default alternate 1 and sent bulk data that no
  8051 code was servicing — hence the timeout on the first one-byte OUT to
  `0x01`, with libusb and IOUSBHost alike.

This replaces the earlier conclusion that macOS hits a "host-API conformance
boundary". No DriverKit/raw-endpoint path is needed if the hypothesis holds.

## Consequences for the backend

1. The host must load FX2 firmware into RAM before the protocol works. This is
   the same pattern as several existing libsigrok drivers (`fx2lafw`,
   `hantek-dso`, `saleae-logic16`), which use `ezusb_upload_firmware()` and
   firmware files from the sigrok firmware directory.
2. After loading, the driver claims interface 0 and stays in alternate 0. It
   must not call `SET_INTERFACE(1)` or reset the device.
3. The 230,913-byte OUT on `0x02` sent after the restart is a separate payload
   (probably an FPGA configuration image). It also has to be provided as a
   firmware file. Its nature is not established.
4. TiePie's firmware images cannot be committed. A sigrok-style
   `sigrok-fwextract-*` tool or a documented extraction from the user's own
   SDK installation is the expected distribution model; publication terms
   still depend on the written TiePie permission.

## Verification steps

1. **macOS, no SDK needed:** connect the HS5 and run
   `examples/macos/hs5-usb-probe`. Expected: `total_length=171`, no strings,
   `Firmware state: fx2-bootloader`.
2. **Linux cold plug:** follow
   [the cold-capture section](../../docs/LINUX_USB_CAPTURE.md#captura-en-frío-carga-del-firmware-fx2).
   Expected: `0xa0` RAM writes between `CPUCS=1` and `CPUCS=0` at a first
   device address, then a new device address with the 60-byte descriptor.
3. **Extract** the image with `research/usb_fx2_firmware_extract.py`.
4. **macOS load:** `examples/macos/hs5-fx2-load /tmp/hs5-fx2.fw`. Expected:
   renumeration and `Firmware state: firmware-running`.
5. **macOS replay:** run `hs5-usb-replay` with a private replay exported from a
   Linux block trace. Expected: transfer 3 (`0x01` OUT) and the 11-byte
   `0x81` reply now complete. This was the transport gate.
