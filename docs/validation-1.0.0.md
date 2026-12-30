# 1.0.0 validation — 2026-12-18

## Host

`ASAN_OPTIONS=detect_leaks=1 tests/host/run.sh` passed with AddressSanitizer, UndefinedBehaviorSanitizer and LeakSanitizer:

- 79 existing regressions and example-source checks.
- Runtime, memory, event-queue, namespace and transport integration tests, including a 10,000-event workload.
- int64/uint64 boundaries, double, overflow, function/result annotations and void/null.
- Buffers, little-endian reads/writes, overlapping copy, UTF-8 length/slice/find and split/join/replace.
- Dynamic/typed records, nested fields and schema errors.
- Rooted filesystem reads/writes, path-escape rejection, read-only mode and simulated NVS with exact uint64 preservation.
- Persistent REPL state without replaying history, recovery after compilation errors and Serial REPL.

Build the CLI with `tools/build-cli.sh`. Run end-to-end checks with `python3 -m unittest discover -s tests -p 'test_cli.py'`: version, check/run/disasm and exit codes, REPL functions/objects/buffers, persistent open handles, no duplicate historical writes, filesystem roots/read-only/symlinks, EOF and incomplete blocks.

`cpplint` passes with the existing workflow filters and a 130-character line limit. Workflow YAML was parsed with PyYAML; `git diff --check` was clean.

## Cross-compilation

Arduino CLI 1.6.1, Arduino-ESP32 3.3.7:

| Board | Example | Flash, bytes | Static global data, bytes |
| --- | --- | ---: | ---: |
| ESP32 | storage_data | 569031 | 25200 |
| ESP32-C3 | serial_repl | 579006 | 16472 |
| ESP32-S3 | freertos_events | 1117272 | 47292 |

The storage_data example was also built for ESP32-C3 and ESP32-S3. These numbers describe the recorded local build: firmware/static-data sizes, not measured runtime heap usage or execution time. Version metadata is checked separately in the CLI test and source files.

CI retains a two-core-version matrix for ESP32/C3/S3; new examples are included in the build loop. The earlier full example build is documented in the [runtime-stage report](validation-runtime.md).

## Limits of the original validation run

No board was connected during the original 2026-12-18 run. LittleFS/SD, real flash/NVS after power loss, light/deep sleep and wakeup, Serial REPL on physical UART/USB, electrical peripherals and a 24-hour HIL run were not physically validated then. Host NVS simulation is not a flash test. Arduino-ESP32 3.0.7 remains in the CI matrix; the newer local cross-build run used 3.3.7. Subsequent physical checks, where available, are recorded separately.

The memory budget remains conservative VM accounting, not isolation of every compiler/Arduino/C++ callback allocation. Physical sleep and flash operations cannot be preempted by tick. See the [guide](data-storage-cli.md) for these contracts.

## Subsequent physical validation

See the [ESP32-C3 SuperMini hardware report](hardware-validation-esp32c3.md), [measured empty-program memory overhead](memory-footprint-esp32c3.md) and [larger controller example](telemetry-controller.md). These follow-up checks supplement, rather than replace, the original cross-compilation/host report.
