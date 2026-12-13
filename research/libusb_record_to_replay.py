#!/usr/bin/env python3
"""Convert a private libusb_record_preload.c recording into an HS5R replay.

The output matches research/usb_trace_replay_export.py (format version 1),
including the 0x88 event-wait and SDK idle-time flags, so the same
examples/macos/hs5-usb-replay can run it. Payloads are never printed; the
output file is mode 0600 and must stay private.
"""

import argparse
import collections
from pathlib import Path
import struct
import sys


EVENT = struct.Struct("<BBBBHHiIIQQQ")
EV_CONTROL, EV_BULK, EV_INTERRUPT, EV_SUBMIT, EV_DONE, EV_CANCEL = range(1, 7)
TRANSFER_TYPE_BULK, TRANSFER_TYPE_INTERRUPT = 2, 3
MAGIC_IN, MAGIC_OUT, VERSION = b"HS5U", b"HS5R", 1
RECORD_HEADER = struct.Struct("<BBBBHHII")
WAIT_FOR_EVENT, PRE_DELAY = 0x01, 0x02
MIN_PRE_DELAY_MS = 2
EVENT_ENDPOINT = 0x88


def read_events(data):
    if data[:4] != MAGIC_IN:
        raise ValueError("not an HS5U recording")
    events, offset = [], 4
    while offset < len(data):
        if offset + EVENT.size > len(data):
            raise ValueError("truncated event header")
        (kind, endpoint, request_type, request, value, index, result,
         out_length, in_length, start, end, ident) = EVENT.unpack_from(data, offset)
        offset += EVENT.size
        out = data[offset:offset + out_length]
        offset += out_length
        inp = data[offset:offset + in_length]
        offset += in_length
        if len(out) != out_length or len(inp) != in_length:
            raise ValueError("truncated event payload")
        events.append(dict(kind=kind, endpoint=endpoint,
                           request_type=request_type, request=request,
                           value=value, index=index, result=result, out=out,
                           data_in=inp, start=start, end=end, id=ident))
    return events


def operations(events):
    """Return completed transfers as dicts with submit/complete times."""
    pending, ops = {}, []
    for event in events:
        kind = event["kind"]
        if kind == EV_CONTROL:
            if event["result"] < 0:
                continue
            ops.append(dict(type="control", endpoint=0, submit=event["start"],
                            complete=event["end"], **{k: event[k] for k in (
                                "request_type", "request", "value", "index",
                                "out", "data_in")}))
        elif kind in (EV_BULK, EV_INTERRUPT):
            if event["result"] < 0:
                continue
            ops.append(dict(type="bulk" if kind == EV_BULK else "interrupt",
                            endpoint=event["endpoint"], submit=event["start"],
                            complete=event["end"], out=event["out"],
                            data_in=event["data_in"]))
        elif kind == EV_SUBMIT:
            pending[event["id"]] = event
        elif kind == EV_DONE:
            submit = pending.pop(event["id"], None)
            if submit is None:
                raise ValueError("async completion without submission")
            if event["result"] < 0:
                continue  # cancelled, timed out or failed: not replayed
            transfer_type = event["request_type"]
            ops.append(dict(
                type="bulk" if transfer_type == TRANSFER_TYPE_BULK else
                "interrupt" if transfer_type == TRANSFER_TYPE_INTERRUPT else
                f"type{transfer_type}",
                endpoint=event["endpoint"], submit=submit["start"],
                complete=event["end"], out=submit["out"],
                data_in=event["data_in"]))
    ops.sort(key=lambda op: op["submit"])
    return ops


def select_session(ops, session):
    """Split at each 8051 reset (CPUCS=1) and return the chosen session."""
    starts = [i for i, op in enumerate(ops)
              if op["type"] == "control" and op["request"] == 0xA0 and
              op["value"] == 0xE600 and op["out"] == b"\x01"]
    if not starts:
        raise ValueError("no CPUCS reset found")
    bounds = starts + [len(ops)]
    sessions = [ops[bounds[i]:bounds[i + 1]] for i in range(len(starts))]
    return sessions, sessions[session]


def mark(ops):
    """Set WAIT_FOR_EVENT and the idle time before each submission.

    Idle time is measured from the latest USB activity (any earlier
    submission or any completion) before the submission, like the gap between
    consecutive usbmon records.
    """
    completions = sorted(op["complete"] for op in ops)
    outstanding = None
    done = 0
    for position, op in enumerate(ops):
        op["flags"] = 0
        if outstanding is not None and outstanding["complete"] <= op["submit"]:
            op["flags"] |= WAIT_FOR_EVENT
            outstanding = None
        while done < len(completions) and completions[done] <= op["submit"]:
            done += 1
        activity = [ops[position - 1]["submit"]] if position else []
        if done:
            activity.append(completions[done - 1])
        op["idle_ms"] = max(0, (op["submit"] - max(activity)) // 1000) \
            if activity else 0
        if op["endpoint"] == EVENT_ENDPOINT:
            outstanding = op


def encode(op):
    endpoint, direction_in = op["endpoint"], bool(op["endpoint"] & 0x80)
    flags = op["flags"]
    if op["type"] == "control":
        if op["request_type"] != 0x40:
            raise ValueError(f"unsupported control type 0x{op['request_type']:02x}")
        return RECORD_HEADER.pack(0, 0, op["request"], flags & WAIT_FOR_EVENT,
                                  op["value"], op["index"], len(op["out"]),
                                  0) + op["out"]
    if op["type"] not in ("bulk", "interrupt"):
        raise ValueError(f"unsupported transfer {op['type']}")
    kind = (2 if direction_in else 1) + (2 if op["type"] == "interrupt" else 0)
    payload = b"" if direction_in else op["out"]
    expected = op["data_in"] if direction_in else b""
    if direction_in and not expected:
        raise ValueError(f"zero-length receive on 0x{endpoint:02x}")
    index = 0
    if op["idle_ms"] >= MIN_PRE_DELAY_MS:
        flags |= PRE_DELAY
        index = min(op["idle_ms"], 0xFFFF)
    return RECORD_HEADER.pack(kind, endpoint, 0, flags, 0, index,
                              len(payload), len(expected)) + payload + expected


def summarize(sessions):
    for number, ops in enumerate(sessions):
        counts = collections.Counter(
            (op["type"], f"0x{op['endpoint']:02x}") for op in ops)
        print(f"session {number}: {len(ops)} transfers, "
              f"{sum(1 for op in ops if op['flags'] & WAIT_FOR_EVENT)} event waits, "
              f"{sum(1 for op in ops if op['idle_ms'] >= MIN_PRE_DELAY_MS)} delays; "
              + ", ".join(f"{t} {e}: {n}" for (t, e), n in sorted(counts.items())))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("recording", type=Path)
    parser.add_argument("output", type=Path, nargs="?")
    parser.add_argument("--session", type=int, default=-1,
                        help="session (split at CPUCS resets) to export; "
                             "default: last")
    args = parser.parse_args(argv)
    try:
        sessions, _ = select_session(operations(read_events(
            args.recording.read_bytes())), 0)
        for ops in sessions:
            mark(ops)
        summarize(sessions)
        chosen = sessions[args.session]
        if args.output:
            data = b"".join(encode(op) for op in chosen)
            args.output.write_bytes(MAGIC_OUT + struct.pack(
                "<II", VERSION, len(chosen)) + data)
            args.output.chmod(0o600)
            print(f"exported {len(chosen)} transfers to private file {args.output}")
    except (OSError, ValueError, IndexError) as exc:
        print(f"convert failed: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
