# Data, storage and CLI/REPL — 1.0.2

## Numbers and types

New types: int64, uint64, double, null, buffer, record and void results.

```text
import types
set ticks:uint64 18446744073709551615u64
set delta:int64 -9223372036854775808i64
set ratio:double 1e-3f64
func next(value:uint64):uint64
    return value + 1u64
endfunc
func log(value:string):void
    print $value
    return
endfunc
print = types.name(ticks)
```

Suffixes: i64, u64, f64. Unsuffixed literals retain int32/float32 behavior; integers outside int32 need a suffix. Exponents are supported. `types.int/int64/uint64/float/double(value)` explicitly converts values, including numeric strings. `types.string(value)` formats a scalar; `types.name(value)` returns its type name.

Integer operations check overflow, division by zero and MIN/-1. Mixing signed/unsigned integers or 64-bit integers with floating-point numbers requires explicit conversion to avoid silent loss of low bits. Explicit float/double conversion may round. Converting float/double to integer requires a finite, integral, in-range value. Integer arithmetic and NVS storage never route uint64 through double.

Parameter/result annotations are checked at compile time where types are known, and at runtime for dynamic values. Supported widening: int→int64, int→float/double, float→double; signed→unsigned requires explicit conversion. Typed functions must return a value of the declared type on the executed path. A void call produces null if used as an expression. Untyped functions retain a default integer-zero return.

`set value:int64 expr` declares a type; unannotated assignments retain previous type inference. null compares through ==/!= and is false in conditions; null arithmetic errors. `print = expression` prints an expression; legacy literal and `$variable` print forms remain. Printing consumes its temporary stack value, so long print loops do not fill the operand stack.

String literals accept `\n`, `\r`, `\t`, `\0`, `\\` and `\"`. Other escapes are rejected. Raw NUL bytes in source files are forbidden; use the escape for a NUL string value.

## Buffers

```text
import bytes as b
set packet b.new(16)
b.writeU64(packet, 0, 18446744073709551615u64)
b.writeI64(packet, 8, -5i64)
print = b.readU64(packet, 0)
```

- `bytes.new(size)`, `len(buffer)`, `get(buffer,index)`, `set(buffer,index,byte)`, `fill(buffer,byte)`: qualify each call with bytes or its alias.
- `slice(buffer,start,count)` copies data; `copy(dst,dstOffset,src,srcOffset,count)` handles overlap correctly.
- `fromString(text)` copies the string's bytes; `toString(buffer)` validates UTF-8 and the string-length limit.
- `readI64/readU64/readF64(buffer,offset)` and corresponding write functions use eight-byte little-endian values. F64 uses IEEE-754 double; non-finite results are rejected by the VM.

A buffer is limited to 65536 bytes and the overall VM budget. Arbitrary bytes, including zero, are supported. Out-of-bounds access or byte values outside 0..255 error.

## Structures: named-field records

```text
import records as r
set sample r.typed("Sample", "sequence:uint64,label:string")
set sample.sequence 7u64
set sample.label "sensor"
set dynamic r.new()
set dynamic.sample sample
print = dynamic.sample.sequence
```

`records.new()` creates a dynamic record. `records.typed(name,schema)` creates a closed schema, such as x:int64,label:string, whose fields initially contain null. Field assignments validate declared types; unknown fields error. `records.get(record,key)`, `set(record,key,value)`, `has(record,key)` support dynamic keys. Dotted fields also support nesting. Qualified module/global names are resolved separately from record-field access.

Records have reference semantics: assigning a record shares it rather than cloning it. Arrays/records can refer to each other and create cycles, which GC handles. These are data structures, not classes: no methods, inheritance or constructors. Maximum 128 fields per record; field names up to 64 bytes.

## UTF-8 strings

Import `strings as s`:

- `s.length(text)` counts Unicode code points; `s.bytes(text)` counts bytes.
- `s.slice(text,start,count)` and `s.find(text,needle,start)` use code-point indices; find returns -1 when absent.
- `s.split(text,separator)` returns an array; `s.join(array,separator)` joins strings.
- `s.replace(text,pattern,replacement)`, `s.trim(text)`, `s.upperAscii(text)`, `s.lowerAscii(text)`.

UTF-8 length/slice/find reject invalid sequences. Indices are not grapheme indices: combining characters and emoji sequences may span multiple code points. Case conversion intentionally handles ASCII only, preserving other bytes. Empty split separators and replacement patterns are forbidden. String limits are measured in bytes; oversized results error instead of being truncated.

## Filesystem API

Firmware mounts the filesystem; the library never formats it automatically.

```cpp
xeno.setFileSystem(LittleFS);                     // Source imports.
xeno.configureFiles(LittleFS, "/scripts", true); // Data root and write permission.
```

```text
import files as f
import bytes as b
set file f.open("hello.txt", "w")
f.write(file, b.fromString("Hello 🌍"))
f.close(file)
set file f.open("hello.txt", "r")
print = b.toString(f.read(file, 256))
f.close(file)
```

`files.open(path,mode)` returns an integer handle; modes are r/w/a. At most 16 open files. `read(handle,count)` returns up to count bytes, including an empty buffer at EOF. `write(handle,buffer)` returns the byte count; a short write errors. Each read/write handles at most 4096 bytes.

Also available: close, flush, size, position, seek, exists, remove, rename, mkdir, rmdir and list, qualified with files or its alias. size/position return uint64; seek accepts uint64 with a portable UINT32_MAX bound. list returns up to 256 names in filesystem-dependent order. Unsupported operations, such as mkdir on SPIFFS, may return false. Closed/stale handles error; IDs are not reused during the service lifetime.

Data access is unconfigured by default. configureFiles permits reading and explicitly enables writes via its boolean argument. Absolute script paths are still relative to the configured root. Escaping through .., control bytes and backslashes is forbidden. The data root is independent of the import root. This is API access control, not OS isolation of arbitrary C++ callbacks.

Normal completion/errors close files. REPL sessions preserve handles between commands until close/reset/quit/stop.

## NVS

```cpp
xeno.configureNVS("app", true); // Dedicated namespace; writes explicitly enabled.
```

`nvs.set(key,value)`, `get(key,fallback)`, `has(key)`, `remove(key)`, `clear()` are qualified with nvs. Namespace/key length is 1..15 ASCII letters, digits, underscores or hyphens. Supported values: null, bool, int32, float32, int64, uint64, double, string and buffer. Binary format: XN, version 1, type tag, little-endian numeric payload; no uint64-to-float conversion. Maximum 4096 bytes including the header. Arrays/records are not serialized whole: store their fields or pack a buffer.

ESP32 uses Preferences/NVS, retaining data across resets/deep sleep. Missing keys return the fallback; corrupt/unknown formats error. Writes are rejected in read-only mode. set commits synchronously, so consider flash-operation time and write endurance. Host CLI uses in-process memory simulation, not persistent files.

## Sleep modes

Firmware explicitly enables physical sleep with `xeno.allowPower(true)`. `power.light(duration_us)` and `power.deep(duration_us)` accept uint64 durations from one microsecond to seven days and configure timer wakeup. `power.wakeupCause()` reads the cause without requiring a sleep grant. Physical sleep is unavailable on the host.

Light sleep suspends the MCU and returns the wakeup cause. Deep sleep closes Xeno files/NVS and never returns: firmware boots again after wakeup; VM/RAM objects do not persist, but NVS does. This is separate from cooperative time.sleep.

Physical sleep affects the whole device. The embedding firmware owns Wi-Fi/Bluetooth, watchdog, active peripherals, external wake sources and timer-wakeup configuration. Xeno does not disable the firmware watchdog. tick cannot interrupt a light-sleep operation.

## Host CLI

Linux/Unix, C++17 compiler and pthread; no extra packages required.

```sh
tools/build-cli.sh
build/xeno check examples/program.xeno
build/xeno run examples/program.xeno
build/xeno disasm examples/program.xeno
build/xeno --root ./sandbox --allow-write repl
```

Exit codes: 0 success, 1 language/runtime failure, 2 usage/read failure. Sources are limited to 64 KiB with no raw NUL. The root defaults to the source directory for run/check/disasm or current directory for REPL. Writes require --allow-write. Host FS confines paths and rejects symlinks; this is not an OS sandbox against concurrent filesystem mutation.

REPL preserves values, records, buffers, functions, imports and handles. Earlier commands are compiled for name resolution but never executed again. Expressions print automatically; `= expression` is also accepted. Enter func/if/for/while/namespace blocks over multiple lines. Commands: .help, .globals, .gc, .reset, .load path, .quit. Compilation errors retain existing state; runtime errors do not roll back previous side effects. Function redefinition requires .reset; modifying an already executed import initializer may also require reset. History is limited to 64 KiB, with additional bytecode/string-table limits.

## ESP32 Serial REPL

```cpp
#include <XenoRepl.h>
XenoLanguage xeno;
XenoRepl repl(xeno);
void setup() { Serial.begin(115200); repl.begin(); }
void loop() { repl.poll(); delay(1); }
```

poll reads chunks and drives the VM through tick, so script sleep/input do not block loop. Ctrl-C resets/cancels the session; backspace is supported. Commands: .help, .globals, .gc, .reset, .quit; .load is host-only. During input, incoming lines go to the running program instead of the REPL editor. Configure files, NVS and allowed pins through the usual host API. One task owns the REPL/VM.

Low-level session API: `startEvaluation(chunk)` compiles/starts a new fragment; tick runs slices and isSessionIdle indicates readiness for another fragment. evaluate is a synchronous wrapper. resetSession releases session state while retaining library/storage configuration.
