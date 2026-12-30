#!/usr/bin/env python3
"""Exercise an already flashed Serial REPL on a physical board (requires pyserial)."""
import argparse
from pathlib import Path
import re
import time
import serial

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--port", required=True)
parser.add_argument("--output", type=Path, required=True)
args = parser.parse_args()
transcript = []

with serial.Serial(args.port, 115200, timeout=0.05) as device:
    time.sleep(1)

    def exchange(source):
        device.write((source + "\n").encode())
        device.flush()
        response = bytearray()
        deadline = time.monotonic() + 3
        quiet = time.monotonic() + 0.4
        while time.monotonic() < deadline:
            chunk = device.read(4096)
            if chunk:
                response.extend(chunk)
                quiet = time.monotonic() + 0.3
            elif time.monotonic() >= quiet:
                break
        text = response.decode(errors="replace").replace("\r", "")
        transcript.append(text)
        print(text, end="", flush=True)
        args.output.write_text("".join(transcript))
        return text

    def expect(source, value):
        response = exchange(source)
        if not re.search(r"(?:^|\n)[> .]*" + re.escape(value) + r"\s*(?:\n|$)", response):
            raise RuntimeError("Expected result " + value + " for " + source)

    exchange(".reset")
    exchange("set count 0")
    exchange("set count count + 1")
    expect("count", "1")
    exchange("func add(value:int):int\nreturn value + count\nendfunc")
    expect("add(41)", "42")
    exchange("set broken ???")
    expect("count", "1")
    exchange("import bytes as b")
    exchange("set packet b.new(8)")
    exchange("b.writeU64(packet, 0, 18446744073709551615u64)")
    expect("b.readU64(packet, 0)", "18446744073709551615")
    exchange(".gc")
    exchange(".reset")
    expect('"REPL_TEST_DONE"', "REPL_TEST_DONE")
    exchange(".reset")
print("Physical Serial REPL smoke test passed")
