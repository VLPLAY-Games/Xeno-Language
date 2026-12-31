# ESP32-C3 memory footprint: empty firmware versus empty Xeno program

Measured on the connected ESP32-C3 SuperMini: ESP32-C3 QFN32 revision 0.4, 160 MHz, 4 MB embedded XMC flash, USB Serial/JTAG. Arduino-ESP32 3.3.7; board configuration esp32:esp32:esp32c3:CDCOnBoot=cdc, otherwise default options. Both variants use the same Serial/heap instrumentation and core settings, with no Wi-Fi, application peripherals or filesystem mounted.

The measurements below used the 1.0.0 runtime/compiler. Version 1.0.1 retains that runtime behavior and adds version metadata, documentation, examples and a corrected soak harness; these numbers remain recorded as 1.0.0 measurements rather than a new physical 1.0.1 run. The only difference between sketches is XENO_MEMORY_WITH_LANGUAGE: 0 omits the library; 1 constructs a global XenoLanguage, runs `compile_and_run("")`, then collects garbage. All standard native libraries remain registered as in a normal default instance.

| Metric | Empty firmware | Xeno + empty program | Added by Xeno |
| --- | ---: | ---: | ---: |
| Program storage reported by Arduino CLI | 293184 B | 577490 B | **284306 B (277.64 KiB)** |
| Application .bin file, including image padding | 293328 B | 577664 B | 284336 B |
| Static global RAM reported by Arduino CLI | 14344 B | 16528 B | **2184 B (2.13 KiB)** |
| Stable free 8-bit heap after setup/program | 291972 B | 249628 B | **42344 B (41.35 KiB) more heap consumed** |
| Largest free 8-bit heap block | 147444 B | 114676 B | 32768 B smaller |

Combining added static RAM and reduced free heap gives **44528 B (43.48 KiB)** of observed RAM overhead at this idle point. Do not add the VM's accounting statistic again: it is already part of the measured memory use.

Before compilation, the Xeno variant had 261328 B free heap; after the empty program it had 249628 B. Thus initialization/registry overhead versus the baseline consumed 30644 B of heap, and compiling/loading/running the empty program retained another 11700 B. The VM reported 9380 B for both current and peak accounted memory. This is a conservative VM statistic, not a measurement of every compiler/registry/Arduino allocation or transient peak.

Flash figures describe used application storage, not the entire 4 MB chip or the fixed partition capacity. .bin padding explains why ESP.getSketchSize and Arduino CLI's program-size report differ. The heap figures are snapshots and do not establish worst-case memory requirements. Results depend on core/toolchain/build flags, enabled modules and application behavior; they are not a 0.1.4-versus-1.0.0 memory benchmark.

## Reproduce

The probe is [memory_baseline.ino](https://github.com/VLPLAY-Games/Xeno-Language/blob/main/extras/hardware/memory_baseline/memory_baseline.ino). Build it twice, retaining separate build directories:

```sh
arduino-cli compile --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc \
  --build-property compiler.cpp.extra_flags=-DXENO_MEMORY_WITH_LANGUAGE=0 \
  --build-path /tmp/xeno-empty extras/hardware/memory_baseline
arduino-cli compile --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc \
  --library "$PWD" \
  --build-property compiler.cpp.extra_flags=-DXENO_MEMORY_WITH_LANGUAGE=1 \
  --build-path /tmp/xeno-language extras/hardware/memory_baseline
```

Upload each variant separately using its input directory and read XENO_MEMORY output at 115200 baud. Flashing replaces the current application. Avoid erase-flash: the test does not require destroying unrelated NVS/filesystem data. Compare stable idle samples after the same boot delay. XENO_EMPTY ok=1 confirms that the empty program actually compiled and executed.
