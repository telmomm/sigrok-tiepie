import importlib.util
from pathlib import Path
import struct
import tempfile
import unittest


path = Path(__file__).resolve().parents[2] / "research" / "usb_trace_decode.py"
spec = importlib.util.spec_from_file_location("usb_trace_decode", path)
decoder = importlib.util.module_from_spec(spec)
spec.loader.exec_module(decoder)


class TraceDecodeTest(unittest.TestCase):
    def packet(self, values):
        prefix = b"\x00" * decoder.SAMPLE_WORD_OFFSET * 2
        suffix = b"\x00" * 430
        words = b"".join(struct.pack("<H", value) for value in values)
        return prefix + words + suffix

    def test_decode_uses_fixed_sample_window_and_offset(self):
        expected = list(range(-40, 40)) + [0] * (
            decoder.SAMPLE_COUNT - 80
        )
        words = [value + decoder.ADC_MIDPOINT for value in expected]
        self.assertEqual(decoder.decode(self.packet(words)), expected)

    def test_decode_rejects_short_packet(self):
        with self.assertRaisesRegex(ValueError, "samples require"):
            decoder.decode(b"\x00" * 100)

    def test_reference_fit_detects_channel_layout(self):
        raw = [index - 5000 for index in range(decoder.SAMPLE_COUNT)]
        with tempfile.TemporaryDirectory() as directory:
            reference = Path(directory) / "reference.csv"
            with reference.open("w", encoding="utf-8") as stream:
                stream.write("sample,ch1_volts,ch2_volts\n")
                for index, value in enumerate(raw):
                    stream.write(
                        f"{index},{value * 0.00125 - 0.1},"
                        f"{value * -0.0008 + 0.2}\n"
                    )
            fits = decoder.compare_reference([raw, raw], reference)
        for fit in fits:
            self.assertAlmostEqual(abs(fit["correlation"]), 1.0)
            self.assertLess(fit["maximum_absolute_error_volts"], 1e-12)
        self.assertAlmostEqual(
            fits[0]["scale_volts_per_count"], 0.00125
        )
        self.assertAlmostEqual(
            fits[1]["scale_volts_per_count"], -0.0008
        )


if __name__ == "__main__":
    unittest.main()
