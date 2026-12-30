# ESP32 execution, memory, events and peripherals

Peripheral modules require Arduino-ESP32 3.x. CI pins 3.0.7 and 3.3.7 for ESP32, ESP32-C3 and ESP32-S3. Cross-compilation does not establish physical qualification.

## Cooperative execution

```cpp
xeno.setMemoryLimit(96 * 1024);
xeno.setWatchdogHook(XenoLanguage::feedTaskWatchdog);
if (xeno.compile(source) && xeno.begin()) {
    // Repeat from loop() or one dedicated task:
    xeno.tick(128, 1000);
}
```

`compile` only compiles; `begin` loads and checks the program/budget. `tick(N, us)` executes at most N instructions, checks elapsed time after each instruction, and returns the instruction count. `isRunning`, `isWaiting`, `hasError` distinguish execution, waiting and errors. `stop` removes GPIO subscriptions, closes peripherals, cancels timers and releases object roots. Synchronous `run`/`compile_and_run` yield through `delay(1)` between slices.

`delay`/`time.sleep` suspend the VM until a deadline without blocking inside an instruction. `input` reads chunks until newline, yields between chunks and times out after 30 seconds. Deadlines handle uint32 wraparound. `setClock` supports deterministic tests.

Time budgets are cooperative: tick cannot preempt a C++ callback or synchronous driver operation. I²C uses a 1–50 ms timeout, SPI is limited to 128 bytes per transaction, and UART reads/writes one byte after checking TX space. Shorter hard deadlines require asynchronous firmware drivers. Use `begin`/`tick` for permanent event services.

## Watchdog and FreeRTOS

`setWatchdogHook` runs after each slice, including while waiting, but not after a VM error. `feedTaskWatchdog` resets TWDT only if the current task is already subscribed. The library never changes the global watchdog configuration. Firmware initializes TWDT, subscribes/unsubscribes its task, and yields between ticks, for example through `vTaskDelay(1)`.

One task owns compilation, begin/tick/stop, configuration, GC and drivers. Other tasks may only call `postEvent` and read the atomic dropped-event count. ISRs use `postEventFromISR(type, value, &wake)` and must call `portYIELD_FROM_ISR` if wake is true. The fixed 32-slot queue performs no allocation; overflow returns false and increments `getDroppedEvents`. Scripts never run inside an ISR/network callback.

[freertos_events](../examples/freertos_events/freertos_events.ino) bridges Wi-Fi events to the queue. Network connection/credentials remain in the firmware. XenoLanguage must outlive registered network callbacks.

## Timers and handlers

```text
import events as e
import time as t
func once(timer_id)
    print $timer_id
    e.off(100)
endfunc
e.on(100, "once")
t.after(1000, 100)
```

- `t.after(ms,event)` creates a one-shot timer and returns its ID.
- `t.every(ms,event)` creates a periodic timer; the payload contains its ID.
- `t.cancel(id)` cancels future firings, not already queued events.
- Maximum 16 timers; periods 1..2147483647 ms. Missed periods are coalesced rather than replayed in a burst.
- `e.on(type,"namespace.function")` subscribes a function with exactly one parameter; `e.off(type)` removes it.
- `e.emit(type,value)` posts nonblockingly to the same queue.
- `e.watch(pin,type,mode)`/`e.unwatch(pin)` manage GPIO subscriptions. Constants are `e.RISING`, `e.FALLING`, `e.CHANGE` with an alias, or unqualified without one. Configure pin mode separately. Up to eight subscriptions on approved pins; payload is the pin number. The application handles debouncing.

Explicit `halt` stops the whole VM. Implicit main-code completion retains the event service while handlers/timers remain. Removing them all ends execution. Handlers run sequentially at instruction boundaries outside other functions. Sleep/input suspend the entire VM, not just one handler: handlers are not independent coroutines. Instruction quotas apply separately to the main code and each handler. Events never reset the main-code quota.

## Memory budget and GC

Set `setMemoryLimit(bytes)` before running: minimum 4096, default 128 KiB. Accounted state includes stack, bytecode, tables/strings, variables, call frames, arrays, buffers, records, handlers, timers, queue and driver reservations. Statistics: `getMemoryUsage`, `getPeakMemoryUsage`; explicit GC: `collectGarbage`.

Accounting conservatively uses container capacities, string lengths and node/metadata estimates. It does not intercept every allocation: compiler sources/structures, firmware C++ registries, GC scratch space, FreeRTOS/Arduino heap and arbitrary callback allocations are outside this isolation. Preserve physical heap headroom and measure on hardware. Driver reservations are estimates and actual usage depends on ESP-IDF.

Managed growth first checks the budget, collects garbage under pressure and errors if space remains insufficient. GC marks stack/global/local values, native-call arguments and nested arrays/records, then frees unreachable strings/arrays/buffers/records, including cycles. Live handles remain stable; freed slots are reused. Bytecode strings remain rooted while the program/session needs them. Do not retain native object handles after a call without a script root. Use the supplied callback context; reentering compile/begin/tick/stop on the same VM from a callback is unsupported.

## Logic and namespaces

`&&`/`||` short-circuit and return bool. `break` exits the nearest loop. `continue` advances a for counter or rechecks a while condition. Mixed nested loops and loops inside functions are supported.

```text
namespace sensor
set limit 10
func ready(value)
    return value > limit
endfunc
endnamespace
import math as m
set valid sensor.ready(m.abs(-20))
```

`namespace`/`endnamespace` create top-level scopes for functions/globals, including nested scopes and qualified names. `import module as alias` also works for file modules. Function parameters/assignments remain local. Older standard modules retain short function names without aliases; UART/I²C/SPI/ADC/PWM use qualified names by default to avoid read/open name collisions. Data/storage modules also use qualified names; see the [data guide](data-storage-cli.md).

## Peripheral modules

Firmware grants pins through `setAllowedPins`/`addAllowedPin`; modules check permissions/ranges before driver access. UART controllers other than console UART0, I²C0 and SPI must be reserved for Xeno. Sharing controller ownership with other code is unsupported. The host chooses unused pins and supplies safe wiring.

| Module | Calls | Limits/result |
| --- | --- | --- |
| `uart` | `uart.open(port,baud,rx,tx)`, `close(port)`, `available(port)`, `read(port)`, `write(port,byte)` | Qualify each call with uart. UART0 reserved; others depend on SoC. 8N1, 300..2000000 baud, 256-byte buffers. read returns -1 if empty; write errors instead of waiting for TX space. |
| `i2c` | `i2c.open(sda,scl,hz,timeout_ms)`, `close()`, `write(address,array,stop)`, `read(address,count,stop)` | Qualify with i2c. Master I²C0; 10 kHz..1 MHz; 1..50 ms; addresses 8..119; up to 128 bytes. write returns count; read an array. NACK/timeout/short reads error; stop=false supports repeated start. |
| `spi` | `spi.open(sck,miso,mosi,cs,hz,mode)`, `close()`, `transfer(array)` | Qualify with spi. 10 kHz..40 MHz; modes 0..3; MSB first; up to 128 bytes; full duplex returns an array. CS surrounds each transaction. |
| `adc` | `adc.resolution(bits)`, `attenuation(pin,level)`, `read(pin)`, `millivolts(pin)` | Qualify with adc. Portable range 9..12 bits; attenuation 0..3 maps to Arduino values. ADC channel availability checked; voltage calibrated by Arduino. |
| `pwm` | `pwm.attach(pin,hz,bits)`, `write(pin,duty)`, `detach(pin)` | Qualify with pwm. LEDC 3.x; portable 1..14 bits. Unsupported frequency/resolution or no free channels errors. Duty 0..2^bits-1. |

Driver errors stop the VM; previous side effects are not rolled back. Normal completion/error, stop or next compilation closes Xeno-owned drivers and removes GPIO subscriptions. Persistent REPL sessions keep resources until closed/reset/stopped. `setPeripherals` accepts a custom XenoPeripherals backend, which must outlive XenoLanguage and follow this contract.

## Tests and hardware harness

`tests/host/run.sh` covers regressions, virtual clocks/wraparound, async input, GC, quotas, namespaces, short-circuit logic, cross-thread events, queue overflow, fake transport and 10,000 events with ordering/memory-stability checks. ASan/UBSan are enabled; LeakSanitizer uses `ASAN_OPTIONS=detect_leaks=1` and runs in CI. Test the serial monitor separately: `python3 -m unittest discover -s tests/hardware -p 'test_*.py'` (fake serial, no board).

`.github/workflows/esp32-build.yml` builds all examples on pinned cores for three board families. The manual `.github/workflows/esp32-soak.yml` HIL job needs a runner labelled xeno-esp32-hil, Arduino CLI/core and pyserial. Repository variables: XENO_HIL_FQBN and XENO_HIL_PORT. It flashes board_soak, defaults to 24 hours, checks events, heap integrity, loss/stalls/resets and saves JSON measurements.

After flashing: `python3 tests/hardware/soak.py --port /dev/ttyUSB0 --seconds 86400`. No telemetry means no pass. The harness exercises the VM on an MCU; electrical GPIO/ADC/PWM, UART loopback and real I²C/SPI devices require separate wiring/fixtures. See validation reports for tests actually completed.
