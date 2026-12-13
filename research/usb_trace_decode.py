#!/usr/bin/env python3
"""Decode private HS5 block packets using the provisional framing hypothesis."""

import argparse
import csv
import io
from pathlib import Path
import struct
import subprocess
import sys


SAMPLE_WORD_OFFSET = 809
SAMPLE_COUNT = 10000
ADC_MIDPOINT = 32768


def read_packets(capture, bus, device):
    command = [
        "tshark", "-n", "-r", str(capture), "-Y",
        f"usb.bus_id == {bus} && usb.device_address == {device} && "
        "usb.urb_type == 0x43 && usb.endpoint_address == 0x86 && "
        "usb.urb_status == 0",
        "-T", "fields", "-E", "separator=/t", "-E", "occurrence=f",
        "-e", "usb.data_len", "-e", "usb.capdata", "-e",
        "usb.data_fragment",
    ]
    result = subprocess.run(command, capture_output=True, text=True, check=True)
    if result.stderr:
        print(f"{capture}: tshark: {result.stderr.strip()}", file=sys.stderr)
    csv.field_size_limit(sys.maxsize)
    packets = []
    for row in csv.reader(io.StringIO(result.stdout), delimiter="\t"):
        if len(row) != 3:
            raise ValueError("Malformed HS5 data completion")
        expected = int(row[0])
        data = bytes.fromhex(row[1].replace(":", "")) + bytes.fromhex(
            row[2].replace(":", "")
        )
        if len(data) != expected:
            raise ValueError(
                f"Incomplete HS5 data packet: {len(data)} of {expected} bytes"
            )
        packets.append(data)
    if len(packets) != 2:
        raise ValueError(f"Expected two successful HS5 data packets, got {len(packets)}")
    return packets


def decode(packet):
    start = SAMPLE_WORD_OFFSET * 2
    end = start + SAMPLE_COUNT * 2
    if len(packet) < end:
        raise ValueError(
            f"Data packet has {len(packet)} bytes; samples require {end}"
        )
    return [
        word - ADC_MIDPOINT
        for (word,) in struct.iter_unpack("<H", packet[start:end])
    ]


def compare_reference(channels, reference):
    with reference.open(newline="", encoding="utf-8") as source:
        rows = list(csv.DictReader(source))
    if len(rows) != SAMPLE_COUNT:
        raise ValueError(
            f"Reference has {len(rows)} rows; expected {SAMPLE_COUNT}"
        )
    expected = [
        [float(row[name]) for row in rows]
        for name in ("ch1_volts", "ch2_volts")
    ]
    fits = []
    for raw, volts in zip(channels, expected):
        raw_mean = sum(raw) / SAMPLE_COUNT
        volt_mean = sum(volts) / SAMPLE_COUNT
        numerator = sum(
            (value - raw_mean) * (sample - volt_mean)
            for value, sample in zip(raw, volts)
        )
        raw_sum = sum((value - raw_mean) ** 2 for value in raw)
        volt_sum = sum((sample - volt_mean) ** 2 for sample in volts)
        if raw_sum <= 0 or volt_sum <= 0:
            raise ValueError("Cannot fit a constant data channel")
        correlation = numerator / (raw_sum * volt_sum) ** 0.5
        scale = numerator / raw_sum
        offset = volt_mean - scale * raw_mean
        maximum_error = max(
            abs(sample - (scale * value + offset))
            for value, sample in zip(raw, volts)
        )
        fits.append({
            "correlation": correlation,
            "scale_volts_per_count": scale,
            "offset_volts": offset,
            "maximum_absolute_error_volts": maximum_error,
        })
    return fits


def write_csv(path, channels):
    with path.open("w", newline="", encoding="utf-8") as target:
        writer = csv.writer(target)
        writer.writerow(("sample", "ch1_raw", "ch2_raw"))
        writer.writerows(
            (index, channels[0][index], channels[1][index])
            for index in range(SAMPLE_COUNT)
        )


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bus", required=True, type=int)
    parser.add_argument("--device", required=True, type=int)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--reference", type=Path)
    parser.add_argument("capture", type=Path)
    args = parser.parse_args(argv)
    try:
        channels = [decode(packet) for packet in read_packets(
            args.capture, args.bus, args.device
        )]
        if args.output:
            write_csv(args.output, channels)
        print(f"decoded {len(channels)} channels x {SAMPLE_COUNT} raw samples")
        if args.reference:
            for number, fit in enumerate(compare_reference(channels,
                                                           args.reference), 1):
                print(
                    f"CH{number}: correlation={fit['correlation']:.9f}; "
                    f"scale={fit['scale_volts_per_count']:.12g} V/count; "
                    f"offset={fit['offset_volts']:.12g} V; "
                    f"max_error={fit['maximum_absolute_error_volts']:.12g} V"
                )
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        print(f"decode failed: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
