// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0

#include <vector>

#include "../runtime/xeno_peripherals.h"

namespace {
struct Entry {
    const char* name;
    std::vector<XenoDataType> args;
    XenoDataType result;
};
XenoLibrary module(const char* name, const std::vector<Entry>& entries) {
    XenoLibrary library;
    library.name = name;
    for (const auto& entry : entries) {
        XenoNativeFunction function;
        // Peripherals deliberately use qualified names: uart.read and i2c.read coexist.
        function.name = String(name) + "." + entry.name;
        function.parameters = entry.args;
        function.result_type = entry.result;
        String operation(entry.name);
        function.invoke = [name, operation](XenoNativeContext& context, const std::vector<XenoValue>& args, XenoValue& result,
                                            String& error) {
            if (!context.peripherals) {
                error = "No peripheral backend configured";
                return false;
            }
            return context.peripherals->call(name, operation, context, args, result, error);
        };
        library.functions.push_back(function);
    }
    return library;
}
}  // namespace
XenoLibrary xenoUARTLibrary() {
    return module("uart", {{"open", {TYPE_INT, TYPE_INT, TYPE_INT, TYPE_INT}, TYPE_INT},
                           {"close", {TYPE_INT}, TYPE_INT},
                           {"available", {TYPE_INT}, TYPE_INT},
                           {"read", {TYPE_INT}, TYPE_INT},
                           {"write", {TYPE_INT, TYPE_INT}, TYPE_INT}});
}
XenoLibrary xenoI2CLibrary() {
    return module("i2c", {{"open", {TYPE_INT, TYPE_INT, TYPE_INT, TYPE_INT}, TYPE_INT},
                          {"close", {}, TYPE_INT},
                          {"write", {TYPE_INT, TYPE_ARRAY, TYPE_BOOL}, TYPE_INT},
                          {"read", {TYPE_INT, TYPE_INT, TYPE_BOOL}, TYPE_ARRAY}});
}
XenoLibrary xenoSPILibrary() {
    return module("spi", {{"open", {TYPE_INT, TYPE_INT, TYPE_INT, TYPE_INT, TYPE_INT, TYPE_INT}, TYPE_INT},
                          {"close", {}, TYPE_INT},
                          {"transfer", {TYPE_ARRAY}, TYPE_ARRAY}});
}
XenoLibrary xenoADCLibrary() {
    return module("adc", {{"resolution", {TYPE_INT}, TYPE_INT},
                          {"attenuation", {TYPE_INT, TYPE_INT}, TYPE_INT},
                          {"read", {TYPE_INT}, TYPE_INT},
                          {"millivolts", {TYPE_INT}, TYPE_INT}});
}
XenoLibrary xenoPWMLibrary() {
    return module("pwm", {{"attach", {TYPE_INT, TYPE_INT, TYPE_INT}, TYPE_INT},
                          {"write", {TYPE_INT, TYPE_INT}, TYPE_INT},
                          {"detach", {TYPE_INT}, TYPE_INT}});
}
