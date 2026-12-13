#!/usr/bin/env python3
"""Check a tentative HS5 sample-rate field without printing USB data."""

import argparse
from decimal import Decimal, InvalidOperation
import json
from pathlib import Path
import re
import subprocess
import sys

from usb_trace_compare import phase, read_trace
from usb_trace_summary import read_window


def actual_rate(log):
    lines = log.read_text(encoding="utf-8").splitlines()
    rates = [
        match.group(1)
        for line in lines
        if (match := re.match(r"^Sample rate: (\S+) Hz;", line))
    ]
    if len(rates) != 1:
        raise ValueError(f"{log}: expected one actual sample rate")
    try:
        rate = Decimal(rates[0])
    except InvalidOperation as exc:
        raise ValueError(f"{log}: invalid sample rate") from exc
    if not rate.is_finite() or rate <= 0:
        raise ValueError(f"{log}: sample rate must be finite and positive")
    return rate


def check_run(capture, log, bus, device):
    rate = actual_rate(log)
    window = read_window(log)
    rows = read_trace(capture, bus, device)
    if len(rows) < 2276:
        raise ValueError(f"{capture}: expected at least 2276 HS5 records")
    record = rows[2275]
    if record["metadata"] != ("S", 3, 1, -115, 8, 8):
        raise ValueError(f"{capture}: unexpected metadata at record 2276")
    if not record["length_matched"] or len(record["data"][0]) != 8 or record["data"][1]:
        raise ValueError(f"{capture}: selected data field is incomplete")
    if phase(record["timestamp"], window) != "during":
        raise ValueError(f"{capture}: record 2276 is outside the start window")
    candidate = int.from_bytes(record["data"][0][4:8], "little")
    return rate, Decimal(candidate) * 10 == rate


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bus", required=True, type=int)
    parser.add_argument("--device", required=True, type=int)
    parser.add_argument("--run", nargs=2, type=Path, action="append", required=True,
                        metavar=("CAPTURE", "LOG"))
    args = parser.parse_args(argv)
    if not 1 <= args.bus <= 65535 or not 1 <= args.device <= 127:
        parser.error("bus must be 1..65535 and device address must be 1..127")
    try:
        results = [check_run(capture, log, args.bus, args.device)
                   for capture, log in args.run]
    except subprocess.CalledProcessError as exc:
        print(f"tshark failed: {exc.stderr.strip()}", file=sys.stderr)
        return 1
    except (OSError, ValueError, UnicodeError) as exc:
        print(f"hypothesis check failed: {exc}", file=sys.stderr)
        return 1
    mismatches = sum(not matches for _, matches in results)
    print(json.dumps({
        "runs": len(results),
        "distinct_actual_rates": len({rate for rate, _ in results}),
        "matching_runs": len(results) - mismatches,
        "mismatching_runs": mismatches,
    }, indent=2))
    return 1 if mismatches else 0


if __name__ == "__main__":
    sys.exit(main())
