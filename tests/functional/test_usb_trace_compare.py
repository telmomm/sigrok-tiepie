import json
from pathlib import Path
import subprocess
import sys
import unittest
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
from unittest.mock import patch


sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "research"))
import usb_trace_compare as trace


class TraceComparisonTest(unittest.TestCase):
    def test_compare_excludes_unstable_and_incomplete_records(self):
        def record(data, length_matched=True):
            return {
                "timestamp": trace.Decimal("5"),
                "metadata": ("S", 3, 1, -115, 2, 2),
                "data": (data, b""),
                "length_matched": length_matched,
            }

        a = [record(b"aa"), record(b"aa"), record(b"aa", False)]
        b = [record(b"bb"), record(b"bb"), record(b"bb")]
        repeat = [record(b"aa"), record(b"cc"), record(b"aa")]
        window = {"begin": "4.000000000", "end": "6.000000000"}
        result = trace.compare([a, b, repeat], [window] * 3)
        self.assertEqual(result["length_matched_data_records"], 2)
        self.assertEqual(result["unstable_baseline_records"], 1)
        self.assertEqual(len(result["candidate_records"]), 1)
        self.assertEqual(result["candidate_records"][0]["ordinal"], 1)
        self.assertEqual(result["candidate_records"][0]["phases"], ["during"] * 3)
        self.assertNotIn("aa", json.dumps(result))

    def test_rejects_misaligned_sequences(self):
        a = [{"metadata": ("S", 3, 1, -115, 2, 2)}]
        b = [{"metadata": ("C", 3, 1, 0, 2, 0)}]
        with self.assertRaisesRegex(ValueError, "alignment"):
            trace.compare([a, b, a])
        with self.assertRaisesRegex(ValueError, "equal record counts"):
            trace.compare([a, [], a])

    def test_repeats_must_be_stable_within_both_groups(self):
        def record(data):
            return {
                "timestamp": trace.Decimal("5"),
                "metadata": ("S", 3, 1, -115, 2, 2),
                "data": (data, b""),
                "length_matched": True,
            }

        a = [record(b"aa"), record(b"aa")]
        b = [record(b"bb"), record(b"bb")]
        repeat_a = [record(b"aa"), record(b"aa")]
        extra_b = [record(b"bb"), record(b"cc")]
        result = trace.compare([a, b, repeat_a, extra_b])
        self.assertEqual(result["baseline_runs"], 2)
        self.assertEqual(result["variant_runs"], 2)
        self.assertEqual(result["unstable_variant_records"], 1)
        self.assertEqual([item["ordinal"] for item in result["candidate_records"]], [1])
        extra_a = [record(b"aa"), record(b"cc")]
        result = trace.compare([a, b, repeat_a, extra_a, b], extra_a_count=1)
        self.assertEqual((result["baseline_runs"], result["variant_runs"]), (3, 2))
        self.assertEqual(result["unstable_baseline_records"], 1)
        self.assertEqual([item["ordinal"] for item in result["candidate_records"]], [1])
        with self.assertRaisesRegex(ValueError, "corresponding marker"):
            trace.compare([a, b, repeat_a, extra_b], [{}])

    def test_large_data_and_incomplete_field_coverage(self):
        data = "ab" * 140000
        text = (
            f"1.000000001\t140064\t140064\t'S'\t0x03\t0x01\t-115\t140000\t140000\t{data}\t\n"
            "1.000000002\t64\t64\t'C'\t0x03\t0x81\t0\t2\t2\t\t\n"
            "1.000000003\t64\t80\t'S'\t0x03\t0x01\t-115\t2\t2\tabcd\t\n"
        )
        result = subprocess.CompletedProcess([], 0, stdout=text, stderr="")
        with patch.object(trace.subprocess, "run", return_value=result):
            rows = trace.read_trace(Path("trace.pcapng"), 1, 8)
        self.assertEqual([row["length_matched"] for row in rows], [True, False, False])

    def test_main_surfaces_unaligned_error_without_output(self):
        a = [{"metadata": ("S", 3, 1, -115, 2, 2)}]
        b = [{"metadata": ("C", 3, 1, 0, 2, 0)}]
        out, err = StringIO(), StringIO()
        with patch.object(trace, "read_trace", side_effect=[a, b, a]), \
                redirect_stdout(out), patch("sys.stderr", err):
            result = trace.main(["--bus", "1", "--device", "8", "a", "b", "c"])
        self.assertEqual(result, 1)
        self.assertEqual(out.getvalue(), "")
        self.assertIn("alignment", err.getvalue())

    def test_main_pairs_extra_captures_with_windows(self):
        def fake_trace(path, bus, device):
            return [{
                "timestamp": trace.Decimal("5"),
                "metadata": ("S", 3, 1, -115, 2, 2),
                "data": (b"bb" if path.name.startswith("b") else b"aa", b""),
                "length_matched": True,
            }]

        window = {"begin": "4.000000000", "end": "6.000000000"}
        out = StringIO()
        with patch.object(trace, "read_trace", side_effect=fake_trace), \
                patch.object(trace, "read_window", return_value=window) as read_window, \
                redirect_stdout(out):
            result = trace.main([
                "--bus", "1", "--device", "8",
                "--logs", "a.log", "b.log", "a2.log",
                "--repeat-b", "b2", "b2.log",
                "--repeat-a", "a3", "a3.log",
                "a", "b", "a2",
            ])
        self.assertEqual(result, 0)
        report = json.loads(out.getvalue())
        self.assertEqual((report["baseline_runs"], report["variant_runs"]), (3, 2))
        self.assertEqual(report["candidate_records"][0]["phases"], ["during"] * 5)
        self.assertEqual([call.args[0].name for call in read_window.call_args_list],
                         ["a.log", "b.log", "a2.log", "a3.log", "b2.log"])

    def test_extra_captures_require_original_logs(self):
        err = StringIO()
        with redirect_stderr(err), self.assertRaises(SystemExit) as exc:
            trace.main(["--bus", "1", "--device", "8",
                        "--repeat-b", "b2", "b2.log", "a", "b", "a2"])
        self.assertEqual(exc.exception.code, 2)
        self.assertIn("require --logs", err.getvalue())


if __name__ == "__main__":
    unittest.main()
