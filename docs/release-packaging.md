# Arduino Library ZIP packaging

Download **Xeno-Language-v1.0.1.zip** from the [1.0.1 release](https://github.com/VLPLAY-Games/Xeno-Language/releases/tag/v1.0.1). In Arduino IDE, use **Sketch → Include Library → Add .ZIP Library**, then select the archive. Install the Espressif ESP32 board package separately; peripheral modules need Arduino-ESP32 3.x.

The archive has one root directory:

```text
Xeno-Language/
  library.properties
  LICENSE
  NOTICE
  README.md
  src/
    XenoLanguage.h
    XenoRepl.h
    xeno/...
  examples/
    serial_repl/serial_repl.ino
    telemetry_controller/telemetry_controller.ino
    ...
  docs/...
  data/math.xeno
```

This follows the same layout as the 0.1.4 release archive, whose root was named Xeno-Language-master. The root folder name is different; library.properties, src and examples remain directly beneath it. The new archive also includes guides and the math compatibility wrapper. There is no additional nested repository directory, .git, CI configuration, build output or vendored toolchain. Version metadata is 1.0.1 and architectures=esp32. Both public headers are listed in includes.

The ZIP is intended for Arduino installation. For the host CLI, test suites and packaging tools, clone the Git repository instead.

## Reproduce the archive

```sh
python3 tools/package-arduino.py --ref HEAD
```

The tool resolves the revision once, packages only tracked library files, rejects nonregular/hidden paths and validates required entries and ZIP integrity. Entry order, timestamps and permissions are fixed for reproducibility. Specify --output to choose a destination.

Validate Arduino CLI installation into an isolated user directory:

```sh
ARDUINO_LIBRARY_ENABLE_UNSAFE_INSTALL=true \
ARDUINO_DIRECTORIES_USER=/tmp/xeno-zip-user \
arduino-cli lib install --zip-path build/Xeno-Language-v1.0.1.zip
```

The unsafe-install setting is Arduino CLI's opt-in for local ZIP installation; use only an archive whose source you trust. Compilation must also be checked using the installed library, not an explicit path to a different checkout.

The v1.0.1 tag identifies the exact source of the Arduino ZIP, including the English guides, physical validation records, memory probe and larger controller example. Version 1.0.0 is already indexed by Arduino and is not replaced or retagged. The compiler/runtime behavior is unchanged in 1.0.1; the patch updates version metadata, fixes startup ordering in the board soak example and adds documentation/validation tooling.
