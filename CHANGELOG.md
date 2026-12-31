# Changelog

## 1.0.2 — 2026-12-31

- Fix Arduino Lint LD003 by moving the hardware probe sketches from tests/hardware to extras/hardware; update their documentation paths.
- Include the relocated hardware probes in the Arduino Library ZIP.
- Update library, API and CLI version metadata to 1.0.2. Compiler/runtime behavior is unchanged.

## 1.0.1 — 2026-12-31

- Fix board_soak startup ordering: wait for script handler registration before posting events.
- Publish all guides in English and update their links.
- Add physical ESP32-C3 SuperMini validation, measured empty-firmware versus empty-program memory overhead and reproducible hardware probes.
- Add the larger telemetry-controller example, verified on the board and host.
- Add reproducible Arduino Library ZIP packaging matching the layout used in 0.1.4.
- Update library/API/CLI version metadata to 1.0.1; retain the already published 1.0.0 release and tag.
- No compiler/runtime behavior changes relative to 1.0.0. Historical physical measurements are labelled with their original tested version.

## 1.0.0 — 2026-12-18

- Add int64/uint64/double literals, checked arithmetic/conversions, null, void results and function/variable type annotations.
- Add GC-managed buffers and dynamic/typed records, field syntax, binary packing and UTF-8 string operations.
- Add rooted filesystem operations, typed Preferences/NVS storage and opt-in physical light/deep sleep.
- Add native host CLI and persistent REPL without replaying prior side effects, plus nonblocking Serial REPL.
- Add data/storage/session regressions, CLI end-to-end checks and ESP32 storage/Serial examples.

### Runtime and standard library changes

- Fix recursive/mutually recursive functions, forward calls, local scopes, frame stack boundaries and relocated control-flow targets.
- Fix comparisons, math expression parsing, argument counts, import resolution and API error results.
- Move mathematical functions into an extensible native library registry; add imported math, arrays, GPIO and time modules.
- Add cooperative `begin`/`tick`, sleep/input suspension, timers, task-watchdog hooks and injectable clocks.
- Add a conservative managed-runtime memory budget and mark/sweep collection of strings and arrays, including cycles and native roots.
- Add short-circuit boolean operators, `break`/`continue`, namespaces and import aliases.
- Add UART, I²C, SPI, ADC and PWM modules for Arduino-ESP32 3.x, plus an injectable peripheral backend.
- Add a fixed-capacity ISR/task event queue, script handlers, GPIO interrupts and a FreeRTOS/Wi-Fi bridge example.
- Add host regression/integration/soak tests, protocol-monitor tests, ESP32/C3/S3 build CI and a hardware soak harness.

Math expressions now require `import math`. New bytecode semantics/opcodes require recompiling scripts. See `docs/runtime-esp32.md` for limits, ownership rules, migration and the distinction between software tests and physical qualification.
