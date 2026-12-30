# Larger application example: telemetry controller

The complete [telemetry_controller sketch](../examples/telemetry_controller/telemetry_controller.ino) contains an embedded Xeno program and its Arduino host. It runs without external wiring. Sensor readings are deliberately simulated; no networking or electrical sensor test is implied.

The application combines:

- A namespace, typed functions, typed mutable records and references shared by event handlers.
- A periodic sample timer and a separate reporting timer.
- A 16-sample circular buffer using little-endian double packing.
- Welford's online mean/sample-variance calculation, standard deviation and a rolling-window mean.
- Hysteresis-based alarm transitions delivered through the event queue.
- Exact uint64 run counters in NVS and a configurable high threshold.
- A 32-byte binary telemetry frame containing the run ID and three double measurements.
- Optional CSV logging inside /xeno-demo on an already mounted LittleFS filesystem.
- UTF-8 string operations, aliased imports, explicit type conversions and orderly timer/handler shutdown.

It takes 30 samples at 200 ms intervals, reports each second and stops after approximately six seconds. The simulated waveform crosses the alarm threshold twice. Flash writes occur at startup/shutdown rather than on every sample. Logging uses a demo CSV file that appends across runs; an application intended to run indefinitely should add rotation/retention limits.

Firmware mounts LittleFS with formatting disabled. If mounting fails, the controller still runs with logging off. It uses the xeno-demo NVS namespace; set high to a double if changing the threshold through another application. A type-mismatched saved setting produces a checked error rather than silently converting arbitrary data.

## Observed ESP32-C3 SuperMini run

Arduino-ESP32 3.3.7, USB CDC enabled:

```text
TELEMETRY CONTROLLER
UTF-8 label length: 8
ALARM sample=4
...
ALARM sample=22
...
Controller finished; samples=30
Controller error=0 VM=73700 peak=78046
```

The same script completed in the host CLI with the firmware-specific fsReady call replaced by false. On the physical board, LittleFS was unformatted, so the file-logging branch was skipped; NVS, timers, statistics and event handling ran. Firmware size: 624840 bytes of application storage; static global data: 16696 bytes. VM statistics are accounted memory, not total process/device RAM.

There is no single largest possible program: source/bytecode limits, configured VM budget, call depth, native allocations and workload all affect capacity. This example demonstrates a larger integrated application rather than claiming a maximum size or unbounded real-time behavior.

Build/upload with Arduino IDE or:

```sh
arduino-cli compile --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc \
  --library "$PWD" examples/telemetry_controller
arduino-cli upload --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc \
  --port /dev/ttyACM0 examples/telemetry_controller
```

The host loop services tick in bounded slices and yields with delay(1). Replace sensor() with a registered native sensor callback, grant the necessary pins and reserve the peripheral controller when adapting it to real hardware. Filesystem writes and native callbacks remain synchronous.
