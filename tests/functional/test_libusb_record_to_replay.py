import importlib.util
from pathlib import Path
import unittest


path = Path(__file__).resolve().parents[2] / "research" / "libusb_record_to_replay.py"
spec = importlib.util.spec_from_file_location("libusb_record_to_replay", path)
conv = importlib.util.module_from_spec(spec)
spec.loader.exec_module(conv)


def event(kind, endpoint=0, request_type=0, request=0, value=0, result=0,
          out=b"", data_in=b"", start=0, end=0, ident=0):
    return conv.EVENT.pack(kind, endpoint, request_type, request, value, 0,
                           result, len(out), len(data_in), start, end,
                           ident) + out + data_in


def recording(*events):
    return conv.MAGIC_IN + b"".join(events)


class RecordToReplayTest(unittest.TestCase):
    def sample(self):
        return recording(
            event(conv.EV_CONTROL, request_type=0x40, request=0xA0,
                  value=0xE600, result=1, out=b"\x01", start=0, end=100),
            event(conv.EV_SUBMIT, 0x88, request_type=2, result=1, start=200,
                  end=200, ident=7),
            event(conv.EV_BULK, 0x01, result=1, out=b"\x10", start=300,
                  end=400),
            event(conv.EV_DONE, 0x88, request_type=2, result=1,
                  data_in=b"\x06", start=200, end=5000, ident=7),
            event(conv.EV_BULK, 0x81, result=2, data_in=b"\x00\x01",
                  start=30000, end=30100),
            event(conv.EV_SUBMIT, 0x88, request_type=2, result=512,
                  start=31000, end=31000, ident=8),
            event(conv.EV_CANCEL, 0x88, request_type=2, start=32000,
                  end=32000, ident=8),
            event(conv.EV_DONE, 0x88, request_type=2, result=-103,
                  start=31000, end=32001, ident=8),
        )

    def test_orders_by_submission_and_drops_cancelled(self):
        ops = conv.operations(conv.read_events(self.sample()))
        self.assertEqual([(op["type"], op["endpoint"]) for op in ops],
                         [("control", 0), ("bulk", 0x88), ("bulk", 0x01),
                          ("bulk", 0x81)])
        self.assertEqual(ops[1]["data_in"], b"\x06")

    def test_marks_event_wait_and_idle_delay(self):
        ops = conv.operations(conv.read_events(self.sample()))
        conv.mark(ops)
        self.assertEqual([op["flags"] for op in ops], [0, 0, 0, 1])
        self.assertEqual(ops[3]["idle_ms"], 25)
        header = conv.RECORD_HEADER.unpack_from(conv.encode(ops[3]))
        self.assertEqual(header[3], conv.WAIT_FOR_EVENT | conv.PRE_DELAY)
        self.assertEqual(header[5], 25)

    def test_splits_sessions_at_cpucs_reset(self):
        ops = conv.operations(conv.read_events(self.sample() + event(
            conv.EV_CONTROL, request_type=0x40, request=0xA0, value=0xE600,
            result=1, out=b"\x01", start=40000, end=40001)))
        sessions, last = conv.select_session(ops, -1)
        self.assertEqual([len(s) for s in sessions], [4, 1])
        self.assertEqual(len(last), 1)

    def test_rejects_truncated_recording(self):
        with self.assertRaisesRegex(ValueError, "truncated"):
            conv.read_events(self.sample()[:-1])


if __name__ == "__main__":
    unittest.main()
