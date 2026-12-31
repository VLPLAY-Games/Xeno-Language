# 1.0.1 release validation — 2026-12-31

Version 1.0.1 packages the English guides, ESP32-C3 hardware records, measured memory overhead, larger controller example and corrected board-soak startup. Version 1.0.0 has already been indexed by Arduino; its tag and release assets are not replaced as part of this patch.

## Source changes

The only compiler/runtime source changes since v1.0.0 are the public version/date strings. The soak example now waits for script-side handler registration before posting its first event. Additional examples and hardware probes reproduce the physical checks. See [CHANGELOG](../CHANGELOG.md) for the patch details.

## Checks completed for 1.0.1

- Host regression/integration tests passed with AddressSanitizer, UndefinedBehaviorSanitizer and LeakSanitizer: extended data/storage/session checks, runtime/memory/events/transport checks and 79 regression cases.
- All seven CLI end-to-end tests passed; `build/xeno --version` returns 1.0.1.
- All six hardware-monitor unit tests passed. These use simulated serial input and are not new physical-board runs.
- Serial REPL cross-compiled for ESP32-C3 with Arduino CLI 1.6.1, Arduino-ESP32 3.3.7 and esp32:esp32:esp32c3:CDCOnBoot=cdc: 584032 bytes of application storage, 16576 bytes of static global data.
- Documentation is in English, local guide links were checked, and git diff --check is clean.

## Arduino ZIP checks

The release package is built from the v1.0.1 source revision by tools/package-arduino.py. The packaging process checks ZIP integrity, required Arduino metadata/headers/examples, a single root directory, retained library paths from the 0.1.4 release archive, exact source correspondence and reproducible output. Installation is tested in a separate Arduino user directory; Serial REPL is compiled against that installed library. See [packaging instructions](release-packaging.md).

## Physical measurements retained from release preparation

The [ESP32-C3 hardware report](hardware-validation-esp32c3.md), [paired memory measurement](memory-footprint-esp32c3.md) and [machine-readable results](measurements/esp32c3-supermini-1.0.0.json) identify the original tested 1.0.0 source. They cover a 180-second/65304-event run, functional smoke tests, Serial REPL, a larger controller, NVS reset/deep-sleep retention and timer wakeup. They are retained as historical measurements, not relabelled as a new physical 1.0.1 run.

LittleFS did not mount and was not formatted. Physical filesystem operations, external-power-loss retention, wired peripherals and a 24-hour soak remain untested. VM accounting is not full firmware allocation isolation, and tick cannot preempt native callbacks/flash/physical sleep.
