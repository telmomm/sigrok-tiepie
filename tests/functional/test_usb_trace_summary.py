import importlib.util
import json
from pathlib import Path
import subprocess
import unittest
from unittest.mock import patch
from contextlib import redirect_stdout, redirect_stderr
from io import StringIO
import tempfile


path = Path(__file__).resolve().parents[2] / "research" / "usb_trace_summary.py"
spec = importlib.util.spec_from_file_location("usb_trace_summary", path)
trace = importlib.util.module_from_spec(spec)
spec.loader.exec_module(trace)


class TraceSummaryTest(unittest.TestCase):
    def test_summarizes_submissions_completions_and_truncation(self):
        data = (
            "1\t64\t64\t'S'\t0x03\t0x86\t-115\t22048\t0\n"
            "2\t22112\t22112\t'C'\t0x03\t0x86\t0\t22048\t22048\n"
            "3\t64\t80\t'C'\t0x03\t0x88\t-2\t0\t0\n"
        )
        result = trace.parse_trace(data)
        self.assertEqual(result["target_records"], 3)
        self.assertEqual(result["truncated_frames"], 1)
        self.assertEqual(result["successful_bulk_completions"], [
            {"endpoint": "0x86", "urb_length": 22048,
             "captured_data_length": 22048, "count": 1}
        ])
        self.assertEqual({event["status"] for event in result["urb_events"]}, {-115, 0, -2})

    def test_rejects_empty_or_malformed_records(self):
        for data in ("", "1\t64\n", "1\t64\t64\t'C'\t0x03\tbad\t0\t1\t1\n"):
            with self.subTest(data=data), self.assertRaises(ValueError):
                trace.parse_trace(data)
        self.assertEqual(trace.parse_trace("", allow_empty=True)["target_records"], 0)

    def test_main_surfaces_tshark_failure_without_success_output(self):
        error = subprocess.CalledProcessError(2, ["tshark"], stderr="bad capture")
        out, err = StringIO(), StringIO()
        with patch.object(trace, "summarize", side_effect=error), redirect_stdout(out), redirect_stderr(err):
            result = trace.main(["--bus", "1", "--device", "8", "broken.pcapng"])
        self.assertEqual(result, 1)
        self.assertEqual(out.getvalue(), "")
        self.assertIn("bad capture", err.getvalue())

    def test_main_combines_reports_without_payload(self):
        fake = {"target_records": 1, "truncated_frames": 0, "urb_events": [],
                "successful_bulk_completions": []}
        out = StringIO()
        with patch.object(trace, "summarize", return_value=fake), redirect_stdout(out):
            result = trace.main(["--bus", "1", "--device", "8", "a.pcapng", "b.pcapng"])
        self.assertEqual(result, 0)
        report = json.loads(out.getvalue())
        self.assertEqual([item["capture"] for item in report["captures"]], ["a.pcapng", "b.pcapng"])
        self.assertNotIn("window", report)

    def test_marker_window_requires_ordered_unique_boundaries(self):
        with tempfile.TemporaryDirectory() as temp:
            log = Path(temp) / "experiment.log"
            log.write_text("MARKER begin 100.000000001\nMARKER end 100.000000002\n")
            self.assertEqual(trace.read_window(log), {
                "begin": "100.000000001", "end": "100.000000002"
            })
            for content in (
                "MARKER begin 100.000000001\n",
                "MARKER begin 100.000000002\nMARKER end 100.000000001\n",
                "MARKER end 100.000000002\nMARKER begin 100.000000001\n",
                "MARKER begin 100.000000001\nMARKER begin 100.000000001\nMARKER end 100.000000002\n",
                "MARKER begin 1 || usb\nMARKER end 100.000000002\n",
            ):
                log.write_text(content)
                with self.subTest(content=content), self.assertRaises(ValueError):
                    trace.read_window(log)

    def test_tshark_filter_includes_exact_marker_bounds(self):
        result = subprocess.CompletedProcess([], 0, stdout="1\t64\t64\t'C'\t0x03\t0x86\t0\t0\t0\n", stderr="")
        with patch.object(trace.subprocess, "run", return_value=result) as run:
            trace.summarize(Path("test.pcapng"), 1, 8, {
                "begin": "100.000000001", "end": "100.000000002"
            })
        command = run.call_args.args[0]
        self.assertIn("frame.time_epoch >= 100.000000001", command[command.index("-Y") + 1])
        self.assertIn("frame.time_epoch <= 100.000000002", command[command.index("-Y") + 1])


if __name__ == "__main__":
    unittest.main()
