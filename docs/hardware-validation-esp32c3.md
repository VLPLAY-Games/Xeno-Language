# ESP32-C3 SuperMini physical validation

These physical tests used the 1.0.0 runtime/compiler while preparing this release. Version 1.0.1 includes their records and the corrected test harness; they are not a new physical run with 1.0.1 metadata. They supplement the original [1.0.0 host/cross-build report](validation-1.0.0.md). Board identification: ESP32-C3 QFN32 revision 0.4, 160 MHz, embedded 4 MB XMC flash, 40 MHz crystal, USB Serial/JTAG. Arduino-ESP32 3.3.7; esp32:esp32:esp32c3:CDCOnBoot=cdc with otherwise default options. Uploaded flash data was checksum-verified by esptool 5.1.0.

## Functional smoke test

The reproducible sketch is extras/hardware/release_smoke/release_smoke.ino in the Git repository. It uses dedicated xeno-hil and xeno-hil-stage NVS namespaces and no external wiring. It checks:

- Recursive factorial, forward/mutual recursion and short-circuit logic without evaluating division by zero.
- Math imports, exact uint64 maximum/int64 minimum buffer round-trips, typed records and UTF-8 code-point operations.
- Rejection of uint64 overflow and out-of-bounds buffer access.
- Persistent evaluation state without replaying earlier side effects.
- NVS retention across a software reset and deep sleep, preserving UINT64_MAX exactly.
- Light sleep returning the timer wakeup cause, followed by a software restart to recover USB visibility.
- Deep sleep with timer wakeup and successful NVS verification after boot; final HIL_DONE failed=0, cause=4.

USB disconnects during physical sleep can hide intervening console output. The test advances its NVS stage only after the preceding checks succeed; the final post-deep-sleep stage provides the observed completion. Temporary NVS test keys are removed on successful completion.

LittleFS mounting failed because the partition was not formatted/usable. The test skipped file operations and did not format or erase the partition. This run does not validate physical filesystem reads/writes.

## Events, watchdog and GC workload

The corrected board_soak example completed a 180-second physical run:

| Metric | Observed |
| --- | ---: |
| Monitor duration | 180.813 s |
| Telemetry samples | 180 |
| Processed events | 65304 |
| Dropped events / reported failures | 0 / 0 |
| Final VM accounted memory | 15846 B |
| Free heap after warmup | 243488 B |
| Heap range from 30 seconds onward | 243488..243488 B |

The example enables/feeds the task watchdog, checks heap integrity and repeatedly creates temporary arrays/strings while processing events. This is a short hardware workload, not a 24-hour qualification or a worst-case latency measurement.

The first attempt failed because the test posted its initial event before main code had subscribed the handler. It then waited forever for that unhandled event. The harness now uses a native ready callback from the script after registration, and only then posts events. The serial monitor correctly rejected the stalled run; the figures above are from the successful rerun.

## Serial REPL and larger program

Serial REPL was compiled using the library installed from the release ZIP in a separate Arduino user directory. The physical probe tests/hardware/repl_smoke.py checks persistent counters, a multiline typed function, recovery after an invalid command, exact uint64 buffer read/write, GC and reset. The board is left running Serial REPL at 115200 baud with a reset session.

The [larger telemetry-controller example](telemetry-controller.md) completed 30 samples and two alarms with no VM error, using NVS, timers, records, statistics and binary buffers. Optional file logging was skipped because LittleFS did not mount. Peak VM accounting: 78046 B.

The paired [empty-firmware/empty-program measurement](memory-footprint-esp32c3.md) records actual flash, static RAM and heap overhead. [Machine-readable measurements](measurements/esp32c3-supermini-1.0.0.json) are provided alongside this report.

## Reproduction and remaining coverage

Build the test sketch with the same FQBN and --library pointing to this checkout, upload to the connected serial port and monitor at 115200. Flashing replaces the application but does not require erase-flash. The stage test will perform resets and physical sleep. For a long soak, upload examples/board_soak and run:

```sh
python3 tests/hardware/soak.py --port /dev/ttyACM0 --seconds 86400
```

A 24-hour run, external-power-loss NVS retention, filesystem flash operations, wired UART loopback, real I²C/SPI devices and GPIO/ADC/PWM fixtures remain untested. The successful smoke run does not establish those results. Pin permissions, controller ownership and cooperative/native-call limitations still apply.
