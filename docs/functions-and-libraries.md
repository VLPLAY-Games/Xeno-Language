# Functions and libraries

Xeno compiles source into bytecode executed by a VM; it does not generate native ESP32 machine code.

## User functions

```text
func factorial(n)
    if n <= 1 then
        return 1
    endif
    return n * factorial(n - 1)
endfunc

set result factorial(6)
print $result
```

Functions support forward calls, recursion, mutual recursion, nested calls and expression arguments. Each call owns its parameters, local assignments and operand-stack boundary. Reads fall back to globals; assignments inside a function are local. Function definitions are top-level. Global values must be initialized before a function reads them. For untyped functions, `return` without an expression and reaching `endfunc` return integer zero. Typed results and `void` follow the [type-annotation rules](data-storage-cli.md). A call used as a statement discards its result.

Arity is checked per call, including nested calls. Unannotated parameters/results are dynamically typed and checked at runtime; optional annotations add compile-time checks where types are known and runtime checks otherwise. Existing statically known assignment types are still checked by the compiler. Integer arithmetic reports overflow. Recursion depth is bounded by the configured stack size; instruction limits also apply.

## Standard modules

Modules must be imported. Their functions use the same call syntax as user functions. Registered modules work without a filesystem.

| Import | Functions | Constants / behavior |
| --- | --- | --- |
| `import math` | `abs(x)`, `max(a,b)`, `min(a,b)`, `sqrt(x)`, `sin(x)`, `cos(x)`, `tan(x)`, `pow(a,b)` | `M_PI`, `M_E`, `M_TAU`, `M_SQRT2`, `M_SQRT3`, `P_LIGHT_SPEED`; angles in radians |
| `import arrays` | `len(array)`, `get(array,index)` | Bounds and element types checked at runtime |
| `import gpio` | `pinMode(pin,mode)`, `digitalRead(pin)`, `digitalWrite(pin,value)`, `analogRead(pin)`, `analogWrite(pin,value)` | `GPIO_INPUT`, `GPIO_OUTPUT`, `GPIO_INPUT_PULLUP`, `GPIO_INPUT_PULLDOWN`; only pins allowed by the host; analog write values 0–255 |
| `import time` | `millis()`, `sleep(milliseconds)` | `sleep` accepts 0–60000 ms and suspends the VM cooperatively; `millis` returns the low 31 bits as a nonnegative integer, wrapping every 2^31 ms |

Write functions and `sleep` return zero. `abs`, `max`, `min` preserve integers when all inputs are integers; `pow` with integer inputs requires an integer result within int32 range. Other math functions return float32 for ordinary inputs. Wide types are supported with checked integer operations and double results where appropriate; transcendental functions require explicit conversion of wide integers to double. Domain errors, non-finite results and integer overflow stop execution. ESP32 pin capabilities and ADC/PWM configuration still depend on the firmware and chip.

```text
import math
import arrays
set root sqrt(16)
array new values 2
array set values 0 root
set answer get(values, 0) + len(values)
print $answer
```

## File modules

Call `xeno.setFileSystem(LittleFS)` (or another `fs::FS`) before compilation. `import lib/helpers` loads `/lib/helpers.xeno`. Nested relative imports resolve against the importing file's directory. Absolute paths, `.` and `..` are normalized; escaping the root is rejected. Repeated and cyclic imports compile each file once. Empty modules are allowed. Depth/count limits apply; already imported files do not consume additional slots.

Bare registered module names take precedence: `import math` selects the native module. Use `import "/math.xeno"` to explicitly load the file. `data/math.xeno` is a compatibility wrapper around `import math`. Imports are resolved before function bodies are compiled. Unaliased imports share their enclosing namespace and conflicting names error. Use `import module as alias` to qualify imported names.

## Register a C++ library

The compiler has no built-in math function name table. The firmware registers descriptors and callbacks through `XenoLanguage::registerLibrary`. Registration survives subsequent compilations and rejects duplicate module/function names within a module. Conflicts between imported modules are compilation errors.

```cpp
XenoLibrary library;
library.name = "sensors";
XenoNativeFunction temperature;
temperature.name = "temperature";
temperature.result_type = TYPE_FLOAT;
temperature.invoke = [](XenoNativeContext&, const std::vector<XenoValue>&,
                        XenoValue& result, String&) {
    result = XenoValue::makeFloat(23.5f); // Replace with a sensor reading.
    return true;
};
library.functions.push_back(temperature);
xeno.registerLibrary(library);
xeno.compile_and_run("import sensors\nset t temperature()\nprint $t");
```

Use `parameters` to declare argument types. `TYPE_FLOAT` accepts int or float values without converting the original argument; callbacks should inspect `type`. `TYPE_ANY` defers checking. Callbacks return `false` and set the error string on failure. `XenoNativeContext` exposes arrays, the allowed-pin list, a read-only string table and `make_string` for interning result strings with the configured length limit. Native callbacks are trusted firmware code: they must validate hardware access and terminate promptly; VM instruction limits cannot interrupt a callback.

## Migration and errors

Add `import math` to scripts using math functions. Former stack commands `abs`, `sqrt`, `max`, `min`, `pow` are replaced by expression calls; ordinary arithmetic operators (including `^`) remain core syntax. Existing GPIO, delay and array commands remain available for compatibility. Strings preserve their bytes, including UTF-8; `//` inside quoted text is not a comment. `&&` and `||` short-circuit.

`compile` returns false for compilation errors. `run` and `compile_and_run` return false for compilation, bytecode-verification or runtime errors. Execution stops at the error; hardware actions already performed are not rolled back. Configure security limits before compiling. This change alters bytecode semantics for comparisons/returns and adds a native-call opcode; rebuild scripts instead of reusing old bytecode.

## Verification

Run `tests/host/run.sh` with a C++11 compiler. It builds the real compiler, VM and modules against small Arduino/FS host adapters, then runs regressions with AddressSanitizer and UndefinedBehaviorSanitizer. These tests do not validate real ESP32 peripherals, Arduino core compatibility or MCU memory usage; build/upload the `standard_libraries` sketch for board testing.

## Cooperative runtime and ESP32 modules

See [runtime, memory, namespaces, events and peripheral APIs](runtime-esp32.md) for the current runtime contracts. See [data, storage and CLI/REPL](data-storage-cli.md) for extended types, buffers, records, files, NVS and sleep. `&&`/`||` now short-circuit; `break`, `continue`, namespace blocks and `import ... as ...` are supported. Sleep and console input yield to `begin`/`tick`.
