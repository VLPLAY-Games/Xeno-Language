#!/usr/bin/env python3
"""Validate an already flashed board_soak sketch via serial; never fabricate HIL results."""
import argparse
import json
from pathlib import Path
import re
import time
import serial

parser = argparse.ArgumentParser()
parser.add_argument("--port", required=True)
parser.add_argument("--seconds", type=int, default=86400)
parser.add_argument("--output", type=Path, default=Path("soak-result.json"))
args = parser.parse_args()
if args.seconds < 60:
    parser.error("--seconds must be at least 60")
result = {"status": "failed", "duration": 0, "samples": 0}
start = time.monotonic()
pattern = re.compile(r"XENO_SOAK ms=(\d+) events=(\d+) vm=(\d+) heap=(\d+) dropped=(\d+) failures=(\d+)")
previous_events = None
last_sample = start
try:
    with serial.Serial(args.port, 115200, timeout=1) as device:
        while time.monotonic() - start < args.seconds:
            line = device.readline().decode("utf-8", errors="replace").strip()
            if line:
                print(line, flush=True)
            if "XENO_SOAK_FAIL" in line or "Guru Meditation" in line or "watchdog got triggered" in line:
                raise RuntimeError("Board reported failure/reset")
            match = pattern.search(line)
            if match:
                ms, events, vm, heap, dropped, failures = map(int, match.groups())
                if dropped or failures or (previous_events is not None and events <= previous_events):
                    raise RuntimeError("Event loss, stalled progress, reset or heap failure")
                previous_events = events
                result.update(events=events, vm_bytes=vm, free_heap=heap)
                result["samples"] += 1
                last_sample = time.monotonic()
            if time.monotonic() - last_sample > 15:
                raise RuntimeError("No board telemetry for 15 seconds")
    if result["samples"] < args.seconds // 3:
        raise RuntimeError("Insufficient telemetry")
    result["status"] = "passed"
except Exception as error:
    result["error"] = str(error)
finally:
    result["duration"] = time.monotonic() - start
    args.output.write_text(json.dumps(result, indent=2) + "\n")
if result["status"] != "passed":
    raise SystemExit(1)
