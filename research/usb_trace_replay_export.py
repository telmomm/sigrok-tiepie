#!/usr/bin/env python3
"""Export a private usbmon replay without committing or printing USB payloads."""

import argparse
import csv
from pathlib import Path
import struct
import subprocess
import sys


FIELDS = (
    "frame.number", "usb.urb_type", "usb.transfer_type",
    "usb.endpoint_address", "usb.urb_status", "usb.urb_len",
    "usb.data_len", "usb.setup.bRequest", "usb.setup.wValue",
    "usb.setup.wIndex", "usb.setup.wLength", "usb.capdata",
    "usb.data_fragment", "frame.time_relative",
)
MAGIC = b"HS5R"
VERSION = 1
RECORD_HEADER = struct.Struct("<BBBBHHII")


def parse_hex(value):
    return bytes.fromhex(value.replace(":", ""))


def int_value(value, default=0):
    return int(value, 0) if value else default


def read_records(capture, bus, device):
    command = [
        "tshark", "-n", "-r", str(capture), "-Y",
        f"usb.bus_id == {bus} && usb.device_address == {device}",
        "-T", "fields", "-E", "separator=/t", "-E", "occurrence=f",
    ]
    for field in FIELDS:
        command.extend(("-e", field))
    result = subprocess.run(command, capture_output=True, text=True, check=True)
    if result.stderr:
        print(f"{capture}: tshark: {result.stderr.strip()}", file=sys.stderr)
    records = []
    csv.field_size_limit(sys.maxsize)
    for row in csv.reader(result.stdout.splitlines(), delimiter="\t"):
        if len(row) != len(FIELDS):
            raise ValueError(f"{capture}: expected {len(FIELDS)} fields, got {len(row)}")
        try:
            records.append({
                "frame": int(row[0]),
                "event": row[1].strip("'"),
                "transfer_type": int_value(row[2]),
                "endpoint": int_value(row[3]),
                "status": int(row[4]),
                "urb_length": int(row[5]),
                "data_length": int(row[6]),
                "request": int_value(row[7]),
                "value": int_value(row[8]),
                "index": int_value(row[9]),
                "length": int_value(row[10]),
                "data": parse_hex(row[11]) + parse_hex(row[12]),
                "time": float(row[13]),
            })
        except (ValueError, ArithmeticError) as exc:
            raise ValueError(
                f"{capture}: malformed USB record in frame {row[0]}"
            ) from exc
    if not records:
        raise ValueError(f"{capture}: no matching USB records; check bus/device")
    return records


def build_operations(records):
    pending = {}
    operations = []
    active = False
    last_time = None
    for record in records:
        key = (record["transfer_type"], record["endpoint"])
        idle = 0.0 if last_time is None else record["time"] - last_time
        last_time = record["time"]
        if record["event"] == "S":
            if not active:
                if record["transfer_type"] != 2 or record["request"] != 0xA0:
                    continue
                active = True
            if key in pending:
                raise ValueError(
                    f"overlapping submissions on endpoint 0x{key[1]:02x}"
                )
            pending[key] = {
                "frame": record["frame"],
                "transfer_type": record["transfer_type"],
                "endpoint": record["endpoint"],
                "request": record["request"],
                "value": record["value"],
                "index": record["index"],
                "length": record["length"],
                "out": record["data"],
                "expected": b"",
                "expected_status": 0,
                "idle_ms": int(idle * 1000),
            }
        elif record["event"] == "C":
            if not active:
                continue
            submission = pending.pop(key, None)
            if submission is None:
                raise ValueError(
                    f"completion without submission in frame {record['frame']}"
                )
            submission["expected_status"] = record["status"]
            submission["completion_frame"] = record["frame"]
            submission["expected"] = record["data"]
            if len(submission["expected"]) != record["data_length"]:
                raise ValueError(
                    f"frame {record['frame']}: incomplete selected completion data"
                )
            operations.append(submission)
    if pending:
        raise ValueError(f"{len(pending)} submissions have no completion")
    operations.sort(key=lambda operation: operation["frame"])

    start = next(
        (index for index, operation in enumerate(operations)
         if operation["transfer_type"] == 2 and operation["request"] == 0xA0),
        None,
    )
    if start is None:
        raise ValueError("vendor reset sequence was not found")
    selected = [operation for operation in operations[start:]
                if operation["expected_status"] == 0]
    mark_event_waits(selected)
    return selected


WAIT_FOR_EVENT = 0x01
PRE_DELAY = 0x02  # bulk/interrupt only: wIndex holds an idle time in ms
MIN_PRE_DELAY_MS = 2


def mark_event_waits(operations):
    """Flag operations that the SDK only submitted after a 0x88 event.

    Reads on 0x88 are replayed in the background. When the trace shows that
    such a read completed before the next operation was submitted, the SDK was
    waiting for that event; the replay must wait as well.
    """
    outstanding = None
    for operation in operations:
        operation["flags"] = 0
        if (outstanding is not None and
                outstanding["completion_frame"] < operation["frame"]):
            operation["flags"] |= WAIT_FOR_EVENT
            outstanding = None
        if operation["transfer_type"] == 3 and operation["endpoint"] == 0x88:
            outstanding = operation


def encode_operation(operation):
    transfer_type = operation["transfer_type"]
    endpoint = operation["endpoint"]
    direction_in = bool(endpoint & 0x80)
    if transfer_type == 2 and operation["request"] == 0xA0:
        kind = 0
        payload = operation["out"]
        expected = b""
        request = operation["request"]
        value = operation["value"]
        index = operation["index"]
        length = operation["length"]
    elif transfer_type == 3:
        kind = 2 if direction_in else 1
        payload = b"" if direction_in else operation["out"]
        expected = operation["expected"] if direction_in else b""
        request = value = index = 0
        length = len(expected)
    elif transfer_type == 1:
        kind = 4 if direction_in else 3
        payload = b"" if direction_in else operation["out"]
        expected = operation["expected"] if direction_in else b""
        request = value = index = 0
        length = len(expected)
    else:
        raise ValueError(
            f"unsupported transfer type {transfer_type} on endpoint "
            f"0x{endpoint:02x}"
        )
    if direction_in and not length:
        raise ValueError(f"zero-length receive on endpoint 0x{endpoint:02x}")
    flags = operation.get("flags", 0)
    delay = operation.get("idle_ms", 0)
    if kind != 0 and delay >= MIN_PRE_DELAY_MS:
        flags |= PRE_DELAY
        index = min(delay, 0xFFFF)
    return RECORD_HEADER.pack(
        kind, endpoint, request, flags, value, index,
        len(payload),
        len(expected),
    ) + payload + expected


def export(capture, output, bus, device):
    records = build_operations(read_records(capture, bus, device))
    data = b"".join(encode_operation(operation) for operation in records)
    output.write_bytes(MAGIC + struct.pack("<II", VERSION, len(records)) + data)
    output.chmod(0o600)
    return len(records)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bus", type=int, required=True)
    parser.add_argument("--device", type=int, required=True)
    parser.add_argument("capture", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args(argv)
    if not 1 <= args.bus <= 65535 or not 1 <= args.device <= 127:
        parser.error("bus must be 1..65535 and device address must be 1..127")
    try:
        count = export(args.capture, args.output, args.bus, args.device)
    except FileNotFoundError as exc:
        print(f"export failed: missing file: {exc}", file=sys.stderr)
        return 1
    except subprocess.CalledProcessError as exc:
        print(f"tshark failed: {exc.stderr.strip()}", file=sys.stderr)
        return 1
    except (OSError, ValueError) as exc:
        print(f"export failed: {exc}", file=sys.stderr)
        return 1
    print(f"exported {count} transfers to private file {args.output}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
