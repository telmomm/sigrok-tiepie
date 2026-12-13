#!/usr/bin/env python3
"""Summarize Linux usbmon transfer metadata without extracting payloads."""

import argparse
from collections import Counter
import csv
from decimal import Decimal
import json
from pathlib import Path
import re
import subprocess
import sys


FIELDS = (
    "frame.number",
    "frame.cap_len",
    "frame.len",
    "usb.urb_type",
    "usb.transfer_type",
    "usb.endpoint_address",
    "usb.urb_status",
    "usb.urb_len",
    "usb.data_len",
)


def parse_trace(text, allow_empty=False):
    """Count target URBs and successful bulk completions by endpoint and size."""
    events = Counter()
    bulk = Counter()
    total = 0
    truncated = 0
    for row in csv.reader(text.splitlines(), delimiter="\t"):
        if len(row) != len(FIELDS):
            raise ValueError(f"Expected {len(FIELDS)} fields, got {len(row)}")
        try:
            frame, captured, original = (int(value) for value in row[:3])
            event = row[3].strip("'")
            transfer_type = int(row[4], 0)
            endpoint = int(row[5], 0)
            status, urb_length, data_length = (int(value) for value in row[6:])
        except ValueError as exc:
            raise ValueError(f"Malformed USB metadata in frame {row[0]}") from exc
        if event not in {"S", "C", "E"} or not 0 <= endpoint <= 255:
            raise ValueError(f"Unexpected URB type or endpoint in frame {frame}")
        if min(captured, original, urb_length, data_length) < 0:
            raise ValueError(f"Negative length in frame {frame}")
        total += 1
        truncated += captured < original
        events[(event, transfer_type, endpoint, status)] += 1
        if event == "C" and transfer_type == 3 and status == 0:
            bulk[(endpoint, urb_length, data_length)] += 1
    if not total and not allow_empty:
        raise ValueError("No matching USB records; check bus and device address")
    return {
        "target_records": total,
        "truncated_frames": truncated,
        "urb_events": [
            {"event": event, "transfer_type": transfer_type,
             "endpoint": f"0x{endpoint:02x}", "status": status, "count": count}
            for (event, transfer_type, endpoint, status), count in sorted(events.items())
        ],
        "successful_bulk_completions": [
            {"endpoint": f"0x{endpoint:02x}", "urb_length": urb_length,
             "captured_data_length": data_length, "count": count}
            for (endpoint, urb_length, data_length), count in sorted(bulk.items())
        ],
    }


def read_window(path):
    markers = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        if not line.startswith("MARKER "):
            continue
        match = re.fullmatch(r"MARKER (begin|end) ([0-9]+\.[0-9]{9})", line)
        if not match or match[1] in markers or (match[1] == "end" and "begin" not in markers):
            raise ValueError("Malformed or duplicate experiment marker")
        markers[match[1]] = match[2]
    if set(markers) != {"begin", "end"} or Decimal(markers["begin"]) >= Decimal(markers["end"]):
        raise ValueError("Experiment markers are missing or out of order")
    return markers


def summarize(path, bus, device, window=None):
    usb_filter = f"usb.bus_id == {bus} && usb.device_address == {device}"
    if window is not None:
        usb_filter += (f' && frame.time_epoch >= {window["begin"]}'
                       f' && frame.time_epoch <= {window["end"]}')
    command = [
        "tshark", "-n", "-r", str(path),
        "-Y", usb_filter,
        "-T", "fields", "-E", "separator=/t", "-E", "occurrence=f",
    ]
    for field in FIELDS:
        command.extend(("-e", field))
    result = subprocess.run(command, capture_output=True, text=True, check=True)
    if result.stderr:
        print(f"{path}: tshark: {result.stderr.strip()}", file=sys.stderr)
    return parse_trace(result.stdout, allow_empty=window is not None)


def main(argv=None):
    parser = argparse.ArgumentParser(
        description="Summarize USB metadata only; no payload bytes are printed."
    )
    parser.add_argument("--bus", required=True, type=int, help="USB bus number")
    parser.add_argument("--device", required=True, type=int, help="USB device address")
    parser.add_argument("--window-log", type=Path, help="experiment log with begin/end markers (one capture only)")
    parser.add_argument("captures", nargs="+", type=Path, help="pcapng capture files")
    args = parser.parse_args(argv)
    if not 1 <= args.bus <= 65535 or not 1 <= args.device <= 127:
        parser.error("bus must be 1..65535 and device address must be 1..127")
    if args.window_log and len(args.captures) != 1:
        parser.error("--window-log requires exactly one capture")
    window = None
    if args.window_log:
        try:
            window = read_window(args.window_log)
        except (OSError, ValueError, UnicodeError) as exc:
            print(f"{args.window_log}: {exc}", file=sys.stderr)
            return 1
    reports = []
    for path in args.captures:
        try:
            if window is not None:
                summarize(path, args.bus, args.device)
            summary = summarize(path, args.bus, args.device, window)
        except FileNotFoundError as exc:
            print(f"{path}: tshark executable not found: {exc}", file=sys.stderr)
            return 1
        except subprocess.CalledProcessError as exc:
            print(f"{path}: tshark failed: {exc.stderr.strip()}", file=sys.stderr)
            return 1
        except (ValueError, UnicodeError) as exc:
            print(f"{path}: {exc}", file=sys.stderr)
            return 1
        reports.append({"capture": str(path), **summary})
    result = {"bus": args.bus, "device": args.device, "captures": reports}
    if window is not None:
        result["window"] = window
    print(json.dumps(result, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main())
