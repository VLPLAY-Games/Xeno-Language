# Earlier runtime-stage validation — 2026-12-18

This is a historical record of the runtime implementation stage before final 1.0.0 packaging. The initial fixes were saved as commit `87b7e1d` using the configured Git author; at that point the commits had not yet been pushed. They have since been published as part of 1.0.0.

## Cross-compilation

Arduino CLI 1.6.1, Arduino-ESP32 3.3.7. All 12 examples built for all three boards: 36 successful builds. This validates firmware compilation/linking, not uploading or running on a physical board.

| Example | ESP32 | ESP32-C3 | ESP32-S3 |
| --- | --- | --- | --- |
| benchmark | passed | passed | passed |
| board_soak | passed | passed | passed |
| bool | passed | passed | passed |
| comparison | passed | passed | passed |
| float_string | passed | passed | passed |
| freertos_events | passed | passed | passed |
| input_max_min | passed | passed | passed |
| loops | passed | passed | passed |
| math | passed | passed | passed |
| math2 | passed | passed | passed |
| nonblocking | passed | passed | passed |
| standard_libraries | passed | passed | passed |

## Host tests

Command: `ASAN_OPTIONS=detect_leaks=1 tests/host/run.sh`. AddressSanitizer, UndefinedBehaviorSanitizer and LeakSanitizer completed successfully.

- 79 regression scenarios and example-source compilation checks.
- Integration scenarios: short-circuit logic, break/continue, namespaces, native/file aliases, call-frame boundaries, empty strings, GC, quotas, async input, virtual clocks, time wraparound, one-shot/periodic timers, cancellation and tick budgets.
- Cross-thread event delivery, FIFO ordering, queue overflow and fake peripheral transport.
- A 10,000-event workload checking ordering, no loss, continued operation and stabilization of accounted memory.

## Hardware-test monitor

`python3 -m unittest discover -s tests/hardware -p 'test_*.py'`: 6 tests passed. Coverage includes valid/missing telemetry, stalled/reset counters, loss/errors and watchdog/panic detection. These monitor tests use fake serial input, not a physical ESP32.

## Static checks

- `cpplint` with the existing CI filters and a 130-character line limit: no errors.
- All workflow YAML parsed successfully with PyYAML.
- `git diff --check`: clean.

## What this run did not establish

- A physical 24-hour run: no board/serial device was available at that stage.
- UART loopback, real I²C/SPI devices, GPIO IRQ, electrical ADC/PWM behavior, real latency or on-board heap/stack usage.
- Arduino-ESP32 3.0.7 is in the CI matrix, but local cross-builds used 3.3.7.
- The conservative VM budget does not intercept every allocation in the compiler, Arduino/FreeRTOS or arbitrary C++ callbacks; tick cannot preempt a native callback.

Hardware commands and API contracts: [guide](runtime-esp32.md). Remaining features: [roadmap](esp32-roadmap.md).
