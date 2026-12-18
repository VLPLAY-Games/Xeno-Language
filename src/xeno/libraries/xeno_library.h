#ifndef SRC_XENO_LIBRARIES_XENO_LIBRARY_H_
#define SRC_XENO_LIBRARIES_XENO_LIBRARY_H_

#include <functional>
#include "../xeno_common.h"

// Native extensions receive values, never VM stack or instruction pointers.
struct XenoNativeContext {
    std::vector<std::vector<XenoValue>>& arrays;
    const std::vector<uint8_t>& allowed_pins;
    const std::vector<String>& strings;
    std::function<XenoValue(const String&)> make_string;
};

struct XenoNativeFunction {
    String name;
    std::vector<XenoDataType> parameters;
    XenoDataType result_type = TYPE_ANY;
    std::function<bool(XenoNativeContext&, const std::vector<XenoValue>&, XenoValue&, String&)> invoke;
};

struct XenoLibrary {
    String name;
    String source;
    std::vector<XenoNativeFunction> functions;
};

std::vector<XenoLibrary> xenoStandardLibraries();
XenoLibrary xenoMathLibrary();
XenoLibrary xenoArraysLibrary();
XenoLibrary xenoGPIOLibrary();
XenoLibrary xenoTimeLibrary();
bool xenoMatchesType(XenoDataType expected, XenoDataType actual);

#endif  // SRC_XENO_LIBRARIES_XENO_LIBRARY_H_
