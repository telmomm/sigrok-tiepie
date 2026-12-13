import hashlib
import importlib.util
from pathlib import Path
import unittest
import zlib


root = Path(__file__).resolve().parents[2]


def load(name):
    spec = importlib.util.spec_from_file_location(name, root / "research" / f"{name}.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


extract = load("tiepie_sdk_fw_extract")
export = load("usb_trace_replay_export")


def record(address, record_type, payload):
    body = bytes([len(payload), address >> 8, address & 0xFF, record_type]) + payload
    return body + bytes([(-sum(body)) & 0xFF])


def binary_ihex(segments):
    data = record(0, 4, b"\x00\x00")
    for address, payload in segments:
        data += record(address, 0, payload)
    return data + record(0, 1, b"")


class BinaryIhexTest(unittest.TestCase):
    def test_parses_records_into_flat_image(self):
        raw = binary_ihex([(0x0000, b"\x02\x00\x10"), (0x0010, b"\xaa")])
        image = extract.flat_image(extract.parse_binary_ihex(raw))
        self.assertEqual(image, b"\x02\x00\x10" + bytes(13) + b"\xaa")

    def test_rejects_bad_checksum(self):
        raw = bytearray(binary_ihex([(0, b"\x01")]))
        raw[-7] ^= 0xFF
        with self.assertRaisesRegex(ValueError, "bad record"):
            extract.parse_binary_ihex(bytes(raw))

    def test_rejects_missing_eof(self):
        with self.assertRaisesRegex(ValueError, "end-of-file"):
            extract.parse_binary_ihex(record(0, 0, b"\x01"))

    def test_finds_hs5_images_among_other_streams(self):
        hs5 = binary_ihex([(0x0000, bytes(range(64))),
                           (0x0100, extract.HS5_DEVICE_DESCRIPTOR)])
        other = binary_ihex([(0x0100, b"\x12\x01" + bytes(64))])
        fpga = b"\xff" * extract.HS5_FPGA_LENGTH
        original = extract.HS5_FPGA_SHA256
        extract.HS5_FPGA_SHA256 = hashlib.sha256(fpga).hexdigest()
        try:
            library = (b"junk" + zlib.compress(other) + b"\x00" * 7 +
                       zlib.compress(hs5) + zlib.compress(fpga) + b"tail")
            (_, fx2), (_, found_fpga) = extract.find_images(library)
        finally:
            extract.HS5_FPGA_SHA256 = original
        self.assertEqual(fx2[0x100:0x100 + 18], extract.HS5_DEVICE_DESCRIPTOR)
        self.assertEqual(found_fpga, fpga)

    def test_requires_both_images(self):
        with self.assertRaisesRegex(ValueError, "found 0 and 0"):
            extract.find_images(b"no images here" * 10)


def operation(frame, endpoint, completion_frame, transfer_type=3):
    return {"frame": frame, "endpoint": endpoint, "transfer_type": transfer_type,
            "completion_frame": completion_frame}


class ReplayEventOrderingTest(unittest.TestCase):
    def test_waits_only_after_event_completed_in_trace(self):
        operations = [
            operation(1, 0x88, 50),   # event read, completes at frame 50
            operation(2, 0x01, 3),    # submitted before the event: no wait
            operation(60, 0x01, 61),  # submitted after the event: wait
            operation(62, 0x81, 63),
        ]
        export.mark_event_waits(operations)
        self.assertEqual([op["flags"] for op in operations], [0, 0, 1, 0])

    def test_encodes_pre_delay_in_index_for_bulk_only(self):
        bulk = {"transfer_type": 3, "endpoint": 0x01, "out": b"\x01",
                "expected": b"", "request": 0, "value": 0, "index": 0,
                "length": 1, "flags": 0, "idle_ms": 26}
        header = export.RECORD_HEADER.unpack_from(export.encode_operation(bulk))
        self.assertEqual(header[3], export.PRE_DELAY)
        self.assertEqual(header[5], 26)
        control = dict(bulk, transfer_type=2, request=0xA0, value=0xE600,
                       idle_ms=50)
        header = export.RECORD_HEADER.unpack_from(export.encode_operation(control))
        self.assertEqual(header[3], 0)
        self.assertEqual(header[5], 0)


if __name__ == "__main__":
    unittest.main()
