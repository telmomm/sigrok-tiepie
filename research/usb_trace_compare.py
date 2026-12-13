#!/usr/bin/env python3
"""Compare three aligned usbmon traces without printing captured data."""

import argparse
import csv
from decimal import Decimal
import io
import json
from pathlib import Path
import subprocess
import sys

from usb_trace_summary import read_window


FIELDS = (
    "frame.time_epoch", "frame.cap_len", "frame.len", "usb.urb_type",
    "usb.transfer_type", "usb.endpoint_address", "usb.urb_status",
    "usb.urb_len", "usb.data_len", "usb.capdata", "usb.data_fragment",
)


def read_trace(path, bus, device):
    command = [
        "tshark", "-n", "-r", str(path), "-Y",
        f"usb.bus_id == {bus} && usb.device_address == {device}",
        "-T", "fields", "-E", "separator=/t", "-E", "occurrence=f",
    ]
    for field in FIELDS:
        command.extend(("-e", field))
    result = subprocess.run(command, capture_output=True, text=True, check=True)
    if result.stderr:
        print(f"{path}: tshark: {result.stderr.strip()}", file=sys.stderr)
    csv.field_size_limit(sys.maxsize)
    rows = []
    for row in csv.reader(io.StringIO(result.stdout), delimiter="\t"):
        if len(row) != len(FIELDS):
            raise ValueError(f"{path}: expected {len(FIELDS)} fields, got {len(row)}")
        try:
            timestamp = Decimal(row[0])
            captured, original = int(row[1]), int(row[2])
            event = row[3].strip("'")
            transfer, endpoint = int(row[4], 0), int(row[5], 0)
            status, urb_length, data_length = (int(value) for value in row[6:9])
            data = tuple(bytes.fromhex(value.replace(":", "")) for value in row[9:])
        except (ValueError, ArithmeticError) as exc:
            raise ValueError(f"{path}: malformed USB record {len(rows) + 1}") from exc
        if (not timestamp.is_finite() or event not in {"S", "C", "E"} or
                not 0 <= endpoint <= 255 or
                min(captured, original, urb_length, data_length) < 0):
            raise ValueError(f"{path}: invalid USB record {len(rows) + 1}")
        rows.append({
            "timestamp": timestamp,
            "metadata": (event, transfer, endpoint, status, urb_length, data_length),
            "data": data,
            "length_matched": captured >= original and data_length > 0
            and sum(map(len, data)) == data_length,
        })
    if not rows:
        raise ValueError(f"{path}: no matching USB records; check bus and device")
    return rows


def phase(timestamp, window):
    if timestamp < Decimal(window["begin"]):
        return "before"
    if timestamp > Decimal(window["end"]):
        return "after"
    return "during"


def compare(traces, windows=None, extra_a_count=0):
    if (len(traces) < 3 or not 0 <= extra_a_count <= len(traces) - 3 or
            len({len(trace) for trace in traces}) != 1):
        raise ValueError("A/B/A traces must have equal record counts")
    if windows is not None and len(windows) != len(traces):
        raise ValueError("Each trace needs a corresponding marker window")
    candidates = []
    length_matched = 0
    unstable_a = 0
    unstable_b = 0
    for ordinal, records in enumerate(zip(*traces), 1):
        a = records[0]
        if any(record["metadata"] != a["metadata"] for record in records[1:]):
            raise ValueError(f"Metadata differs at record {ordinal}; positional alignment is unsafe")
        if not all(record["length_matched"] for record in records):
            continue
        length_matched += 1
        baseline = (records[0], records[2], *records[3:3 + extra_a_count])
        variant = (records[1], *records[3 + extra_a_count:])
        a_values = {record["data"] for record in baseline}
        b_values = {record["data"] for record in variant}
        if len(a_values) > 1:
            unstable_a += 1
        if len(b_values) > 1:
            unstable_b += 1
        if len(a_values) == len(b_values) == 1 and a_values != b_values:
            event, transfer, endpoint, status, urb_length, data_length = a["metadata"]
            candidate = {
                "ordinal": ordinal, "event": event, "transfer_type": transfer,
                "endpoint": f"0x{endpoint:02x}", "status": status,
                "urb_length": urb_length, "data_length": data_length,
            }
            if windows is not None:
                candidate["phases"] = [
                    phase(record["timestamp"], window)
                    for record, window in zip(records, windows)
                ]
            candidates.append(candidate)
    return {
        "target_records_per_trace": len(traces[0]),
        "length_matched_data_records": length_matched,
        "baseline_runs": 2 + extra_a_count,
        "variant_runs": len(traces) - 2 - extra_a_count,
        "unstable_baseline_records": unstable_a,
        "unstable_variant_records": unstable_b,
        "candidate_records": candidates,
    }


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bus", required=True, type=int)
    parser.add_argument("--device", required=True, type=int)
    parser.add_argument("--logs", nargs=3, type=Path, metavar=("A_LOG", "B_LOG", "REPEAT_LOG"))
    parser.add_argument("--repeat-a", nargs=2, type=Path, action="append", default=[],
                        metavar=("CAPTURE", "LOG"), help="additional baseline capture and marker log")
    parser.add_argument("--repeat-b", nargs=2, type=Path, action="append", default=[],
                        metavar=("CAPTURE", "LOG"), help="additional variant capture and marker log")
    parser.add_argument("captures", nargs=3, type=Path, metavar=("A", "B", "REPEAT"))
    args = parser.parse_args(argv)
    if not 1 <= args.bus <= 65535 or not 1 <= args.device <= 127:
        parser.error("bus must be 1..65535 and device address must be 1..127")
    if (args.repeat_a or args.repeat_b) and not args.logs:
        parser.error("--repeat-a and --repeat-b require --logs")
    try:
        extra = args.repeat_a + args.repeat_b
        windows = [read_window(path) for path in args.logs] if args.logs else None
        if windows is not None:
            windows.extend(read_window(log) for _, log in extra)
        paths = args.captures + [capture for capture, _ in extra]
        traces = [read_trace(path, args.bus, args.device) for path in paths]
        result = compare(traces, windows, extra_a_count=len(args.repeat_a))
    except FileNotFoundError as exc:
        print(f"tshark or log file not found: {exc}", file=sys.stderr)
        return 1
    except subprocess.CalledProcessError as exc:
        print(f"tshark failed: {exc.stderr.strip()}", file=sys.stderr)
        return 1
    except (OSError, ValueError, UnicodeError) as exc:
        print(f"comparison failed: {exc}", file=sys.stderr)
        return 1
    print(json.dumps(result, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main())
