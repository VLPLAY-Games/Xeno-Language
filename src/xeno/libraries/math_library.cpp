// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0

#include <cmath>
#include <limits>
#include <vector>

#include "../runtime/xeno_types.h"
#include "xeno_library.h"

XenoLibrary xenoMathLibrary() {
    XenoLibrary library;
    library.name = "math";
    library.source =
        "set M_PI 3.141592653589793\nset M_E 2.718281828459045\n"
        "set M_TAU 6.283185307179586\nset M_SQRT2 1.4142135623730951\n"
        "set M_SQRT3 1.7320508075688772\nset P_LIGHT_SPEED 299792458\n";
    const char* names[] = {"abs", "max", "min", "sqrt", "sin", "cos", "tan", "pow"};
    for (unsigned op = 0; op < 8; ++op) {
        XenoNativeFunction function;
        function.name = names[op];
        function.parameters =
            (op == 1 || op == 2 || op == 7) ? std::vector<XenoDataType>{TYPE_ANY, TYPE_ANY} : std::vector<XenoDataType>{TYPE_ANY};
        function.result_type = TYPE_ANY;
        function.invoke = [op](XenoNativeContext&, const std::vector<XenoValue>& args, XenoValue& result, String& error) {
            for (const auto& value : args)
                if (!xenoNumeric(value.type)) {
                    error = "Numeric math argument required";
                    return false;
                }
            bool wide = false;
            for (const auto& value : args)
                wide = wide || xenoWide(value.type);
            if (wide) {
                if (op == 0) {
                    result = args[0];
                    if (result.type == TYPE_UINT64)
                        return true;
                    if (result.type == TYPE_INT64) {
                        if (result.int64_val == INT64_MIN) {
                            error = "abs overflow";
                            return false;
                        }
                        if (result.int64_val < 0)
                            result.int64_val = -result.int64_val;
                    } else if (result.type == TYPE_DOUBLE)
                        result.double_val = std::fabs(result.double_val);
                    return true;
                }
                if (op == 1 || op == 2) {
                    XenoValue comparison;
                    if (!xenoNumericOp(args[0], args[1], op == 1 ? OP_GT : OP_LT, comparison, error))
                        return false;
                    result = comparison.bool_val ? args[0] : args[1];
                    XenoDataType target = args[0].type == TYPE_DOUBLE || args[1].type == TYPE_DOUBLE ? TYPE_DOUBLE
                                          : args[0].type == TYPE_UINT64                              ? TYPE_UINT64
                                                                                                     : TYPE_INT64;
                    XenoValue converted;
                    if (!xenoCast(result, target, converted, error))
                        return false;
                    result = converted;
                    return true;
                }
                if (op == 7)
                    return xenoNumericOp(args[0], args[1], OP_POW, result, error);
                if (args[0].type != TYPE_DOUBLE) {
                    error = "Convert wide integer explicitly for transcendental math";
                    return false;
                }
                double x = args[0].double_val, value = op == 3   ? std::sqrt(x)
                                                       : op == 4 ? std::sin(x)
                                                       : op == 5 ? std::cos(x)
                                                                 : std::tan(x);
                if (!std::isfinite(value)) {
                    error = "Math domain or overflow";
                    return false;
                }
                result = XenoValue::makeDouble(value);
                return true;
            }
            double a = args[0].type == TYPE_INT ? args[0].int_val : args[0].float_val;
            double b = args.size() > 1 ? (args[1].type == TYPE_INT ? args[1].int_val : args[1].float_val) : 0;
            double value = 0;
            switch (op) {
                case 0:
                    value = std::fabs(a);
                    break;
                case 1:
                    value = a > b ? a : b;
                    break;
                case 2:
                    value = a < b ? a : b;
                    break;
                case 3:
                    value = std::sqrt(a);
                    break;
                case 4:
                    value = std::sin(a);
                    break;
                case 5:
                    value = std::cos(a);
                    break;
                case 6:
                    value = std::tan(a);
                    break;
                case 7:
                    value = std::pow(a, b);
                    break;
            }
            bool integer = (op <= 2 || op == 7) && args[0].type == TYPE_INT && (args.size() == 1 || args[1].type == TYPE_INT);
            if (!std::isfinite(value) || (integer && (value < INT32_MIN || value > INT32_MAX || std::trunc(value) != value)) ||
                std::fabs(value) > std::numeric_limits<float>::max()) {
                error = "Math domain error or overflow";
                return false;
            }
            result = integer ? XenoValue::makeInt(static_cast<int32_t>(value)) : XenoValue::makeFloat(static_cast<float>(value));
            return true;
        };
        library.functions.push_back(function);
    }
    return library;
}
