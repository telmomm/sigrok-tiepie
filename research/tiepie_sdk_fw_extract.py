#!/usr/bin/env python3
"""Extract the HS5 FX2 firmware and FPGA image from a local libtiepie-hw.so.

In the style of sigrok's sigrok-fwextract-* tools: the user supplies their own
copy of TiePie's Linux SDK library and gets two private files:

- tiepie-hs5-fx2.fw   flat 8051 RAM image for ezusb_upload_firmware()
- tiepie-hs5-fpga.bin payload the SDK sends on bulk endpoint 0x02

libtiepie-hw stores its device images as zlib streams in .rodata. FX2 images
are "binary Intel HEX" records (length, address, type, data, checksum). The
HS5 FX2 image is the one whose RAM contains the HS5 device descriptor. The
FPGA image is identified by its length and SHA-256 from SDK 1.5.7, checked
against a Linux usbmon trace on 2026-12-13.

Only offsets, lengths and digests are printed. Output files are mode 0600 and
must not be committed or redistributed without TiePie's written permission.
"""

import argparse
import hashlib
import json
from pathlib import Path
import sys
import zlib


# HS5-530XM device descriptor as served by the running firmware.
HS5_DEVICE_DESCRIPTOR = bytes.fromhex("1201000200000040360e1b00000001020001")
HS5_FPGA_LENGTH = 230913
HS5_FPGA_SHA256 = "30ce21123222823f86f24d918b40b0192498a12446b9bf9bddef38f93d9558d1"
FX2_RAM_END = 0x4000
ZLIB_HEADERS = (b"\x78\x01", b"\x78\x5e", b"\x78\x9c", b"\x78\xda")


def zlib_streams(data):
    """Yield (offset, compressed_length, decompressed) for each zlib stream."""
    index = 0
    while index < len(data) - 2:
        if data[index:index + 2] in ZLIB_HEADERS:
            decoder = zlib.decompressobj()
            try:
                output = decoder.decompress(data[index:])
            except zlib.error:
                output = b""
            if decoder.eof and len(output) > 64:
                used = len(data) - index - len(decoder.unused_data)
                yield index, used, output
                index += used
                continue
        index += 1


def parse_binary_ihex(raw):
    """Return {address: byte} for binary Intel HEX records; ValueError if not."""
    memory = {}
    base = 0
    index = 0
    while index + 5 <= len(raw):
        length = raw[index]
        address = (raw[index + 1] << 8) | raw[index + 2]
        record_type = raw[index + 3]
        record = raw[index:index + 5 + length]
        if len(record) != 5 + length or sum(record) & 0xFF:
            raise ValueError(f"bad record at {index}")
        payload = raw[index + 4:index + 4 + length]
        if record_type == 0:
            for offset, byte in enumerate(payload):
                memory[base + address + offset] = byte
        elif record_type == 1:
            if index + 5 != len(raw):
                raise ValueError("data after end-of-file record")
            return memory
        elif record_type == 4 and length == 2:
            base = int.from_bytes(payload, "big") << 16
        else:
            raise ValueError(f"unsupported record type {record_type}")
        index += 5 + length
    raise ValueError("missing end-of-file record")


def flat_image(memory):
    if not memory or max(memory) >= FX2_RAM_END:
        raise ValueError("image does not fit FX2 main RAM")
    return bytes(memory.get(address, 0) for address in range(max(memory) + 1))


def find_images(library):
    fx2, fpga = [], []
    for offset, used, output in zlib_streams(library):
        if (len(output) == HS5_FPGA_LENGTH and
                hashlib.sha256(output).hexdigest() == HS5_FPGA_SHA256):
            fpga.append((offset, output))
            continue
        try:
            image = flat_image(parse_binary_ihex(output))
        except ValueError:
            continue
        if HS5_DEVICE_DESCRIPTOR in image:
            fx2.append((offset, image))
    if len(fx2) != 1 or len(fpga) != 1:
        raise ValueError(
            f"expected one HS5 FX2 and one FPGA image, found {len(fx2)} and "
            f"{len(fpga)}; is this libtiepie-hw 1.5.7?"
        )
    return fx2[0], fpga[0]


def write_private(path, data):
    path.write_bytes(data)
    path.chmod(0o600)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("library", type=Path, help="libtiepie-hw.so.1.5.7")
    parser.add_argument("output_dir", type=Path)
    args = parser.parse_args(argv)
    try:
        (fx2_offset, fx2), (fpga_offset, fpga) = find_images(
            args.library.read_bytes())
        args.output_dir.mkdir(mode=0o700, parents=True, exist_ok=True)
        fx2_path = args.output_dir / "tiepie-hs5-fx2.fw"
        fpga_path = args.output_dir / "tiepie-hs5-fpga.bin"
        write_private(fx2_path, fx2)
        write_private(fpga_path, fpga)
    except (OSError, ValueError) as exc:
        print(f"extract failed: {exc}", file=sys.stderr)
        return 1
    print(json.dumps({
        "fx2": {"library_offset": hex(fx2_offset), "length": len(fx2),
                "sha256": hashlib.sha256(fx2).hexdigest(),
                "path": str(fx2_path)},
        "fpga": {"library_offset": hex(fpga_offset), "length": len(fpga),
                 "sha256": hashlib.sha256(fpga).hexdigest(),
                 "path": str(fpga_path)},
    }, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main())
