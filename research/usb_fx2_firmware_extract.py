#!/usr/bin/env python3
"""Extract a private EZ-USB FX2 RAM image from a cold-plug usbmon capture.

The HS5 enumerates with the Cypress FX2 default descriptor until host software
loads 8051 firmware with vendor request 0xA0 (the FX2 "firmware load" request)
and releases CPUCS (0xE600). This tool reassembles those RAM writes into a flat
binary image compatible with libsigrok's ezusb_upload_firmware(), writes it
with mode 0600, and prints only addresses, lengths and a SHA-256 digest.

It never prints payload bytes. Do not commit the generated image.
"""

import argparse
import csv
import hashlib
import json
from pathlib import Path
import subprocess
import sys


CPUCS = 0xE600
FX2_RAM_END = 0x4000  # FX2LP main program/data RAM is 0x0000-0x3FFF.
FIELDS = (
    "frame.number", "usb.urb_type", "usb.transfer_type", "usb.bus_id",
    "usb.device_address", "usb.bmRequestType", "usb.setup.bRequest",
    "usb.setup.wValue", "usb.setup.wIndex", "usb.setup.wLength",
    "usb.urb_status", "usb.capdata", "usb.data_fragment",
)


def int_value(value, default=None):
    return int(value, 0) if value else default


def parse_hex(value):
    return bytes.fromhex(value.replace(":", "")) if value else b""


def read_control_writes(capture, bus):
    """Return vendor 0xA0 OUT submissions with their completion status."""
    command = [
        "tshark", "-n", "-r", str(capture), "-Y",
        f"usb.bus_id == {bus} && usb.transfer_type == 0x02",
        "-T", "fields", "-E", "separator=/t", "-E", "occurrence=f",
    ]
    for field in FIELDS:
        command.extend(("-e", field))
    result = subprocess.run(command, capture_output=True, text=True, check=True)
    csv.field_size_limit(sys.maxsize)
    submissions = {}
    writes = []
    for row in csv.reader(result.stdout.splitlines(), delimiter="\t"):
        if len(row) != len(FIELDS):
            raise ValueError(f"expected {len(FIELDS)} fields, got {len(row)}")
        frame = int(row[0])
        event = row[1].strip("'")
        device = int(row[4])
        if event == "S":
            if int_value(row[5]) != 0x40 or int_value(row[6]) != 0xA0:
                continue
            data = parse_hex(row[11]) + parse_hex(row[12])
            length = int_value(row[9], 0)
            if len(data) != length:
                raise ValueError(
                    f"frame {frame}: captured {len(data)} of {length} bytes; "
                    "increase the usbmon snapshot length"
                )
            write = {
                "frame": frame, "device": device,
                "address": int_value(row[7]), "index": int_value(row[8], 0),
                "data": data, "status": None,
            }
            submissions[device] = write
            writes.append(write)
        elif event == "C" and device in submissions:
            submissions.pop(device)["status"] = int(row[10])
    return writes


def select_device(writes, device=None):
    loaders = sorted({w["device"] for w in writes if w["address"] != CPUCS})
    if device is not None:
        if device not in {w["device"] for w in writes}:
            raise ValueError(f"device {device} has no 0xA0 writes")
        return device
    if len(loaders) != 1:
        raise ValueError(
            f"expected one device with FX2 RAM writes, found {loaders or 'none'}"
        )
    return loaders[0]


def assemble(writes):
    """Build (image, segments, cpucs_sequence) from ordered 0xA0 writes."""
    memory = {}
    cpucs = []
    for write in writes:
        if write["status"] not in (0, None):
            raise ValueError(
                f"frame {write['frame']}: write completed with status "
                f"{write['status']}"
            )
        if write["index"] != 0:
            raise ValueError(f"frame {write['frame']}: nonzero wIndex")
        address, data = write["address"], write["data"]
        if address == CPUCS:
            if len(data) != 1:
                raise ValueError(f"frame {write['frame']}: CPUCS write length")
            cpucs.append(data[0])
            continue
        if address + len(data) > FX2_RAM_END:
            raise ValueError(
                f"frame {write['frame']}: write 0x{address:04x}+{len(data)} is "
                "outside FX2 main RAM; review manually"
            )
        if not cpucs or cpucs[-1] != 1:
            raise ValueError(
                f"frame {write['frame']}: RAM write while 8051 not held in reset"
            )
        for offset, byte in enumerate(data):
            previous = memory.setdefault(address + offset, byte)
            if previous != byte:
                raise ValueError(
                    f"frame {write['frame']}: conflicting rewrite at "
                    f"0x{address + offset:04x}"
                )
    if not memory:
        raise ValueError("no FX2 RAM writes found")
    if not cpucs or cpucs[-1] != 0:
        raise ValueError("the 8051 was not released (CPUCS=0) after loading")

    segments = []
    for address in sorted(memory):
        if segments and segments[-1][1] == address:
            segments[-1][1] += 1
        else:
            segments.append([address, address + 1])
    end = max(memory) + 1
    image = bytes(memory.get(address, 0) for address in range(end))
    return image, [(start, stop - start) for start, stop in segments], cpucs


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bus", type=int, required=True)
    parser.add_argument("--device", type=int,
                        help="pre-renumeration device address (default: auto)")
    parser.add_argument("capture", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args(argv)
    try:
        writes = read_control_writes(args.capture, args.bus)
        device = select_device(writes, args.device)
        selected = [w for w in writes if w["device"] == device]
        image, segments, cpucs = assemble(selected)
    except FileNotFoundError as exc:
        print(f"extract failed: missing file: {exc}", file=sys.stderr)
        return 1
    except subprocess.CalledProcessError as exc:
        print(f"tshark failed: {exc.stderr.strip()}", file=sys.stderr)
        return 1
    except ValueError as exc:
        print(f"extract failed: {exc}", file=sys.stderr)
        return 1
    args.output.write_bytes(image)
    args.output.chmod(0o600)
    print(json.dumps({
        "device_address": device,
        "ram_writes": sum(1 for w in selected if w["address"] != CPUCS),
        "cpucs_sequence": cpucs,
        "segments": [{"address": f"0x{a:04x}", "length": n}
                     for a, n in segments],
        "image_length": len(image),
        "image_sha256": hashlib.sha256(image).hexdigest(),
        "output": str(args.output),
    }, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main())
