// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <vector>

#include "xeno_library.h"
#ifdef ARDUINO_ARCH_ESP32
#include <driver/gpio.h>
#endif

XenoLibrary xenoGPIOLibrary() {
    XenoLibrary library;
    library.name = "gpio";
    const char* names[] = {"digitalRead", "analogRead", "digitalWrite", "analogWrite", "pinMode"};
    for (unsigned op = 0; op < 5; ++op) {
        XenoNativeFunction function;
        function.name = names[op];
        function.parameters = op < 2 ? std::vector<XenoDataType>{TYPE_INT} : std::vector<XenoDataType>{TYPE_INT, TYPE_INT};
        function.result_type = TYPE_INT;
        function.invoke = [op](XenoNativeContext& context, const std::vector<XenoValue>& args, XenoValue& result, String& error) {
            int32_t pin = args[0].int_val;
            if (pin < 0 || pin > 255 ||
                std::find(context.allowed_pins.begin(), context.allowed_pins.end(), pin) == context.allowed_pins.end()) {
                error = "Pin not allowed";
                return false;
            }
#ifdef ARDUINO_ARCH_ESP32
            if (pin >= SOC_GPIO_PIN_COUNT || !GPIO_IS_VALID_GPIO(pin)) {
                error = "Invalid GPIO";
                return false;
            }
            if ((op == 2 || op == 3 || (op == 4 && args[1].int_val == OUTPUT)) && !GPIO_IS_VALID_OUTPUT_GPIO(pin)) {
                error = "GPIO cannot be used as output";
                return false;
            }
#endif
            int32_t value = args.size() > 1 ? args[1].int_val : 0;
            result = XenoValue::makeInt(0);
            switch (op) {
                case 0:
                    result = XenoValue::makeInt(digitalRead(pin));
                    break;
                case 1:
                    result = XenoValue::makeInt(analogRead(pin));
                    break;
                case 2:
                    if (value != 0 && value != 1) {
                        error = "Digital value must be 0 or 1";
                        return false;
                    }
                    digitalWrite(pin, value);
                    break;
                case 3:
                    if (value < 0 || value > 255) {
                        error = "Analog value must be 0..255";
                        return false;
                    }
                    analogWrite(pin, value);
                    break;
                case 4:
                    if (value != INPUT && value != OUTPUT && value != INPUT_PULLUP && value != INPUT_PULLDOWN) {
                        error = "Unsupported pin mode";
                        return false;
                    }
                    pinMode(pin, value);
                    break;
            }
            return true;
        };
        library.functions.push_back(function);
    }
    library.source = "set GPIO_INPUT " + String(INPUT) + "\nset GPIO_OUTPUT " + String(OUTPUT) + "\nset GPIO_INPUT_PULLUP " +
                     String(INPUT_PULLUP) + "\nset GPIO_INPUT_PULLDOWN " + String(INPUT_PULLDOWN) + "\n";
    return library;
}
