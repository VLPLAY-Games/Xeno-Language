# Changelog

## 0.2.0 — 2026-12-18

- Fix recursive/mutually recursive functions, forward calls, local scopes, frame stack boundaries and relocated control-flow targets.
- Fix comparisons, math expression parsing, argument counts, import resolution and API error results.
- Move mathematical functions into an extensible native library registry; add imported math, arrays, GPIO and time modules.
- Add cooperative `begin`/`tick`, sleep/input suspension, timers, task-watchdog hooks and injectable clocks.
- Add a conservative managed-runtime memory budget and mark/sweep collection of strings and arrays, including cycles and native roots.
- Add short-circuit boolean operators, `break`/`continue`, namespaces and import aliases.
- Add UART, I²C, SPI, ADC and PWM modules for Arduino-ESP32 3.x, plus an injectable peripheral backend.
- Add a fixed-capacity ISR/task event queue, script handlers, GPIO interrupts and a FreeRTOS/Wi-Fi bridge example.
- Add host regression/integration/soak tests, protocol-monitor tests, ESP32/C3/S3 build CI and a hardware soak harness.

Math expressions now require `import math`. New bytecode semantics/opcodes require recompiling scripts. See `docs/runtime-esp32.ru.md` for limits, ownership rules, migration and the distinction between software tests and physical qualification.
