import json
from pathlib import Path
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from decimal import Decimal
from io import StringIO
from unittest.mock import patch


sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "research"))
import usb_rate_hypothesis as hypothesis


class RateHypothesisTest(unittest.TestCase):
    def test_check_run_matches_and_rejects_unrelated_record(self):
        with tempfile.TemporaryDirectory() as temp:
            log = Path(temp) / "run.log"
            log.write_text("Sample rate: 1000000 Hz; record length: 10000\n"
                           "MARKER begin 1.000000000\nMARKER end 3.000000000\n")
            record = {
                "timestamp": Decimal("2"),
                "metadata": ("S", 3, 1, -115, 8, 8),
                "length_matched": True,
                "data": (b"\x00" * 4 + (100000).to_bytes(4, "little"), b""),
            }
            with patch.object(hypothesis, "read_trace", return_value=[record] * 2276):
                self.assertEqual(hypothesis.check_run(Path("test.pcapng"), log, 1, 8),
                                 (Decimal("1000000"), True))
                record["metadata"] = ("C", 3, 1, 0, 8, 0)
                with self.assertRaisesRegex(ValueError, "unexpected metadata"):
                    hypothesis.check_run(Path("test.pcapng"), log, 1, 8)

    def test_rejects_incomplete_data_and_wrong_window(self):
        with tempfile.TemporaryDirectory() as temp:
            log = Path(temp) / "run.log"
            log.write_text("Sample rate: 500000 Hz; record length: 10000\n"
                           "MARKER begin 1.000000000\nMARKER end 3.000000000\n")
            record = {
                "timestamp": Decimal("4"),
                "metadata": ("S", 3, 1, -115, 8, 8),
                "length_matched": False,
                "data": (b"\x00" * 8, b""),
            }
            with patch.object(hypothesis, "read_trace", return_value=[record] * 2276):
                with self.assertRaisesRegex(ValueError, "incomplete"):
                    hypothesis.check_run(Path("test.pcapng"), log, 1, 8)
                record["length_matched"] = True
                with self.assertRaisesRegex(ValueError, "outside"):
                    hypothesis.check_run(Path("test.pcapng"), log, 1, 8)

    def test_actual_rate_requires_one_valid_rate(self):
        with tempfile.TemporaryDirectory() as temp:
            log = Path(temp) / "run.log"
            for content in ("", "Sample rate: NaN Hz;\n",
                            "Sample rate: 1 Hz;\nSample rate: 2 Hz;\n"):
                log.write_text(content)
                with self.subTest(content=content), self.assertRaises(ValueError):
                    hypothesis.actual_rate(log)

    def test_mismatch_is_reported_without_usb_bytes(self):
        out = StringIO()
        with patch.object(hypothesis, "check_run", return_value=(Decimal("500000"), False)), \
                redirect_stdout(out):
            result = hypothesis.main(["--bus", "1", "--device", "8",
                                      "--run", "trace.pcapng", "run.log"])
        self.assertEqual(result, 1)
        self.assertEqual(json.loads(out.getvalue())["mismatching_runs"], 1)


if __name__ == "__main__":
    unittest.main()
