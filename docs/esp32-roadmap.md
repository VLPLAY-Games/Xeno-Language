# Remaining work for an ESP32 language

The current version is 1.0.1. Source is compiled into VM bytecode, not native ESP32 machine code.

Implemented features include functions/recursion, modules, a cooperative runtime, GC, namespaces, short-circuit logic, loops, peripheral libraries, events/FreeRTOS integration, filesystem access, NVS and sleep modes. The language also provides int64/uint64/double, null/void, type annotations, buffers, dynamic/typed records, UTF-8 operations, a host CLI and Serial REPL.

Guides: [runtime](runtime-esp32.md), [data, storage and REPL](data-storage-cli.md). Validation: [1.0.1 release checks](validation-1.0.1.md), [original 1.0.0 report](validation-1.0.0.md), [physical ESP32-C3 checks](hardware-validation-esp32c3.md).

Remaining areas:

1. **Networking within scripts:** Wi-Fi, DNS, TCP/UDP, HTTP(S) and MQTT with timeouts and cancellation. A firmware-to-script network-event bridge is available today.
2. **Diagnostics and error handling:** structured errors containing file/line/call-stack information, script-level error handling, LSP support and versioned bytecode persistence. CLI/REPL are already implemented.
3. **Additional semantics:** module exports/privacy, explicit global mutation from functions, stepped/reverse for loops and REPL function redefinition without resetting the session.
4. **Richer data features as needed:** graphemes and full Unicode case folding, convenient array/record serialization, user-defined methods/classes. Current records are data structures with reference semantics.
5. **Hard isolation where required:** an allocator/arena covering all dependencies and asynchronous drivers. The conservative VM budget does not intercept every allocation in the compiler, FreeRTOS/Arduino or native callbacks; tick is cooperative.
6. **Physical qualification:** a 24-hour soak, stack/heap/latency measurements, UART loopback, real I²C/SPI devices, GPIO/ADC/PWM fixtures, power-loss NVS retention, filesystem flash operations and broader sleep/wakeup coverage. Basic NVS reset/deep-sleep retention and timer wakeup have been checked on ESP32-C3. Cross-compilation and simulations do not replace these checks.
