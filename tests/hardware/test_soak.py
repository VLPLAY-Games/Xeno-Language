"""Exercise the serial soak monitor without pretending to have a physical board."""
import contextlib
import io
import json
from pathlib import Path
import runpy
import sys
import tempfile
import types
import unittest
from unittest.mock import patch


class MonitorTests(unittest.TestCase):
    def monitor(self, lines):
        clock = [0.0]
        iterator = iter(lines)

        class FakeSerial:
            def __init__(self, *args, **kwargs):
                pass

            def __enter__(self):
                return self

            def __exit__(self, *args):
                pass

            def readline(self):
                clock[0] += 1
                return next(iterator, b"")

        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / "result.json"
            argv = ["soak.py", "--port", "mock", "--seconds", "60", "--output", str(output)]
            with patch.object(sys, "argv", argv), patch("time.monotonic", lambda: clock[0]), \
                    patch.dict(sys.modules, {"serial": types.SimpleNamespace(Serial=FakeSerial)}), \
                    contextlib.redirect_stdout(io.StringIO()):
                try:
                    runpy.run_path(str(Path(__file__).with_name("soak.py")), run_name="__main__")
                except SystemExit as error:
                    self.assertEqual(error.code, 1)
            return json.loads(output.read_text())

    @staticmethod
    def sample(events, failures=0, dropped=0):
        return (f"XENO_SOAK ms=1000 events={events} vm=16000 heap=200000 "
                f"dropped={dropped} failures={failures}\n").encode()

    def test_progress_passes(self):
        result = self.monitor([self.sample(i) for i in range(60)])
        self.assertEqual(result["status"], "passed")
        self.assertEqual(result["samples"], 60)

    def test_no_telemetry_never_passes(self):
        self.assertEqual(self.monitor([])["status"], "failed")

    def test_stalled_counter_fails(self):
        self.assertEqual(self.monitor([self.sample(5), self.sample(5)])["status"], "failed")

    def test_reset_counter_fails(self):
        self.assertEqual(self.monitor([self.sample(5), self.sample(0)])["status"], "failed")

    def test_reported_failures_and_loss_fail(self):
        for failures, dropped in [(1, 0), (0, 1)]:
            self.assertEqual(self.monitor([self.sample(5, failures, dropped)])["status"], "failed")

    def test_watchdog_and_panic_fail(self):
        for line in [b"Guru Meditation Error\n", b"Task watchdog got triggered\n", b"XENO_SOAK_FAIL start\n"]:
            self.assertEqual(self.monitor([line])["status"], "failed")


if __name__ == "__main__":
    unittest.main()
