import importlib.util
from pathlib import Path
import unittest


path = (Path(__file__).resolve().parents[2] / "research"
        / "usb_fx2_firmware_extract.py")
spec = importlib.util.spec_from_file_location("usb_fx2_firmware_extract", path)
extract = importlib.util.module_from_spec(spec)
spec.loader.exec_module(extract)


def write(frame, address, data, device=5, status=0):
    return {"frame": frame, "device": device, "address": address,
            "index": 0, "data": bytes(data), "status": status}


class Fx2FirmwareExtractTest(unittest.TestCase):
    def test_assembles_flat_image_with_gaps(self):
        image, segments, cpucs = extract.assemble([
            write(1, extract.CPUCS, [1]),
            write(2, 0x0000, [0x02, 0x00, 0x10]),
            write(3, 0x0010, [0xAA, 0xBB]),
            write(4, extract.CPUCS, [0]),
        ])
        self.assertEqual(len(image), 0x12)
        self.assertEqual(image[:3], b"\x02\x00\x10")
        self.assertEqual(image[3:0x10], bytes(13))
        self.assertEqual(image[0x10:], b"\xaa\xbb")
        self.assertEqual(segments, [(0x0000, 3), (0x0010, 2)])
        self.assertEqual(cpucs, [1, 0])

    def test_rejects_write_while_cpu_running(self):
        with self.assertRaisesRegex(ValueError, "not held in reset"):
            extract.assemble([write(1, 0x0000, [1]),
                              write(2, extract.CPUCS, [0])])

    def test_rejects_missing_release(self):
        with self.assertRaisesRegex(ValueError, "not released"):
            extract.assemble([write(1, extract.CPUCS, [1]),
                              write(2, 0x0000, [1])])

    def test_reset_only_sequence_has_no_firmware(self):
        # This is what every existing Linux trace contains: the firmware was
        # already running, so the SDK only pulses CPUCS.
        with self.assertRaisesRegex(ValueError, "no FX2 RAM writes"):
            extract.assemble([write(1, extract.CPUCS, [1]),
                              write(2, extract.CPUCS, [0])])

    def test_rejects_conflicting_rewrite(self):
        with self.assertRaisesRegex(ValueError, "conflicting"):
            extract.assemble([
                write(1, extract.CPUCS, [1]),
                write(2, 0x0100, [1]),
                write(3, 0x0100, [2]),
                write(4, extract.CPUCS, [0]),
            ])

    def test_rejects_write_outside_main_ram(self):
        with self.assertRaisesRegex(ValueError, "outside FX2 main RAM"):
            extract.assemble([write(1, extract.CPUCS, [1]),
                              write(2, 0x3FFF, [1, 2])])

    def test_rejects_failed_write(self):
        with self.assertRaisesRegex(ValueError, "status -32"):
            extract.assemble([write(1, extract.CPUCS, [1], status=-32)])

    def test_selects_single_loader_device(self):
        writes = [write(1, extract.CPUCS, [1], device=4),
                  write(2, 0x0000, [1], device=4),
                  write(3, extract.CPUCS, [1], device=9)]
        self.assertEqual(extract.select_device(writes), 4)
        with self.assertRaisesRegex(ValueError, "found none"):
            extract.select_device([write(1, extract.CPUCS, [1])])


if __name__ == "__main__":
    unittest.main()
