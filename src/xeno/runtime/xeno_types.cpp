// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0
#include "xeno_types.h"

#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>

bool xenoNumeric(XenoDataType type) {
    return type == TYPE_INT || type == TYPE_FLOAT || type == TYPE_INT64 || type == TYPE_UINT64 || type == TYPE_DOUBLE;
}
bool xenoWide(XenoDataType type) {
    return type == TYPE_INT64 || type == TYPE_UINT64 || type == TYPE_DOUBLE;
}
const char* xenoTypeName(XenoDataType type) {
    const char* names[] = {"int",   "float",  "string", "bool",   "array",  "any", "null",
                           "int64", "uint64", "double", "buffer", "record", "void"};
    return type <= TYPE_VOID ? names[type] : "invalid";
}
bool xenoParseType(const String& name, XenoDataType& type) {
    for (unsigned i = 0; i <= TYPE_VOID; ++i)
        if (name == xenoTypeName(static_cast<XenoDataType>(i))) {
            type = static_cast<XenoDataType>(i);
            return true;
        }
    return false;
}
bool xenoParseNumber(const String& input, XenoValue& value) {
    if (input.isEmpty())
        return false;
    String text = input;
    bool unsigned_type = text.endsWith("u64"), signed_type = text.endsWith("i64"), double_type = text.endsWith("f64");
    if (unsigned_type || signed_type || double_type)
        text = text.substring(0, text.length() - 3);
    if (text.isEmpty() || text == "-" || text == "+")
        return false;
    char* end = nullptr;
    errno = 0;
    if (double_type || text.indexOf('.') >= 0 || text.indexOf('e') >= 0 || text.indexOf('E') >= 0) {
        if (unsigned_type || signed_type)
            return false;
        double n = std::strtod(text.c_str(), &end);
        if (errno || !end || *end || !std::isfinite(n))
            return false;
        if (double_type)
            value = XenoValue::makeDouble(n);
        else {
            float f = static_cast<float>(n);
            if (!std::isfinite(f))
                return false;
            value = XenoValue::makeFloat(f);
        }
        return true;
    }
    for (size_t i = text[0] == '-' || text[0] == '+' ? 1 : 0; i < text.length(); ++i)
        if (text[i] < '0' || text[i] > '9')
            return false;
    if (unsigned_type) {
        if (text[0] == '-')
            return false;
        uint64_t n = std::strtoull(text.c_str(), &end, 10);
        if (errno || !end || *end)
            return false;
        value = XenoValue::makeUInt64(n);
    } else {
        int64_t n = std::strtoll(text.c_str(), &end, 10);
        if (errno || !end || *end)
            return false;
        if (!signed_type && (n < INT32_MIN || n > INT32_MAX))
            return false;
        value = signed_type ? XenoValue::makeInt64(n)
                            : (n >= INT32_MIN && n <= INT32_MAX ? XenoValue::makeInt(n) : XenoValue::makeInt64(n));
    }
    return true;
}
String xenoNumberString(const XenoValue& value) {
    char buffer[96];
    switch (value.type) {
        case TYPE_INT:
            std::snprintf(buffer, sizeof(buffer), "%ld", static_cast<long>(value.int_val));
            break;
        case TYPE_INT64:
            std::snprintf(buffer, sizeof(buffer), "%lld", static_cast<long long>(value.int64_val));
            break;
        case TYPE_UINT64:
            std::snprintf(buffer, sizeof(buffer), "%llu", static_cast<unsigned long long>(value.uint64_val));
            break;
        case TYPE_FLOAT:
            std::snprintf(buffer, sizeof(buffer), "%.9g", static_cast<double>(value.float_val));
            break;
        case TYPE_DOUBLE:
            std::snprintf(buffer, sizeof(buffer), "%.17g", value.double_val);
            break;
        default:
            return "";
    }
    return buffer;
}
namespace {
long double number(const XenoValue& v) {
    switch (v.type) {
        case TYPE_INT:
            return v.int_val;
        case TYPE_INT64:
            return v.int64_val;
        case TYPE_UINT64:
            return v.uint64_val;
        case TYPE_FLOAT:
            return v.float_val;
        case TYPE_DOUBLE:
            return v.double_val;
        default:
            return 0;
    }
}
bool integer(const XenoValue& v) {
    return v.type == TYPE_INT || v.type == TYPE_INT64 || v.type == TYPE_UINT64;
}
}  // namespace
bool xenoCast(const XenoValue& input, XenoDataType target, XenoValue& result, String& error) {
    if (target == TYPE_ANY || target == input.type) {
        result = input;
        return true;
    }
    if (!xenoNumeric(input.type) || !xenoNumeric(target)) {
        error = "Invalid conversion";
        return false;
    }
    long double n = number(input);
    if (!std::isfinite(n)) {
        error = "Non-finite number";
        return false;
    }
    // Integer conversions never pass through floating point when the source is integral.
    if (integer(input) && (target == TYPE_INT || target == TYPE_INT64 || target == TYPE_UINT64)) {
        if (target == TYPE_UINT64) {
            if ((input.type == TYPE_INT && input.int_val < 0) || (input.type == TYPE_INT64 && input.int64_val < 0)) {
                error = "Unsigned conversion out of range";
                return false;
            }
            result = XenoValue::makeUInt64(
                input.type == TYPE_INT64 ? static_cast<uint64_t>(input.int64_val)
                                         : (input.type == TYPE_INT ? static_cast<uint64_t>(input.int_val) : input.uint64_val));
            return true;
        }
        if (input.type == TYPE_UINT64 && input.uint64_val > INT64_MAX) {
            error = "Signed conversion out of range";
            return false;
        }
        int64_t v = input.type == TYPE_UINT64 ? static_cast<int64_t>(input.uint64_val)
                                              : (input.type == TYPE_INT64 ? input.int64_val : input.int_val);
        if (target == TYPE_INT && (v < INT32_MIN || v > INT32_MAX)) {
            error = "int conversion out of range";
            return false;
        }
        result = target == TYPE_INT ? XenoValue::makeInt(v) : XenoValue::makeInt64(v);
        return true;
    }
    if (target == TYPE_INT || target == TYPE_INT64 || target == TYPE_UINT64) {
        long double low = target == TYPE_UINT64 ? 0 : (target == TYPE_INT ? INT32_MIN : -std::ldexp(1.0L, 63));
        long double high =
            target == TYPE_UINT64 ? std::ldexp(1.0L, 64) : (target == TYPE_INT ? std::ldexp(1.0L, 31) : std::ldexp(1.0L, 63));
        if (n < low || n >= high || std::trunc(n) != n) {
            error = "Integer conversion loses data";
            return false;
        }
        result = target == TYPE_INT ? XenoValue::makeInt(static_cast<int32_t>(n))
                                    : (target == TYPE_INT64 ? XenoValue::makeInt64(static_cast<int64_t>(n))
                                                            : XenoValue::makeUInt64(static_cast<uint64_t>(n)));
    } else if (target == TYPE_FLOAT) {
        float f = static_cast<float>(n);
        if (!std::isfinite(f)) {
            error = "float overflow";
            return false;
        }
        result = XenoValue::makeFloat(f);
    } else
        result = XenoValue::makeDouble(static_cast<double>(n));
    return true;
}
bool xenoNumericOp(const XenoValue& a, const XenoValue& b, uint8_t op, XenoValue& result, String& error) {
    if (!xenoNumeric(a.type) || !xenoNumeric(b.type)) {
        error = "Numeric operands required";
        return false;
    }
    bool compare = op >= OP_EQ && op <= OP_GTE;
    if (integer(a) && integer(b)) {
        bool u = a.type == TYPE_UINT64 || b.type == TYPE_UINT64;
        // Mixed signed/unsigned arithmetic requires an explicit conversion.
        if (u && a.type != b.type) {
            error = "Convert mixed signed/unsigned operands explicitly";
            return false;
        }
        if (u) {
            uint64_t x = a.uint64_val, y = b.uint64_val, n = 0;
            if (compare) {
                bool yes = op == OP_EQ    ? x == y
                           : op == OP_NEQ ? x != y
                           : op == OP_LT  ? x < y
                           : op == OP_GT  ? x > y
                           : op == OP_LTE ? x <= y
                                          : x >= y;
                result = XenoValue::makeBool(yes);
                return true;
            }
            bool overflow = false;
            if (op == OP_ADD)
                overflow = __builtin_add_overflow(x, y, &n);
            else if (op == OP_SUB)
                overflow = __builtin_sub_overflow(x, y, &n);
            else if (op == OP_MUL)
                overflow = __builtin_mul_overflow(x, y, &n);
            else if (op == OP_DIV || op == OP_MOD) {
                if (!y) {
                    error = "Division by zero";
                    return false;
                }
                n = op == OP_DIV ? x / y : x % y;
            } else if (op == OP_POW) {
                n = 1;
                while (y && !overflow) {
                    if (y & 1)
                        overflow = __builtin_mul_overflow(n, x, &n);
                    y >>= 1;
                    if (y)
                        overflow |= __builtin_mul_overflow(x, x, &x);
                }
            } else {
                error = "Unsupported numeric operator";
                return false;
            }
            if (overflow) {
                error = "uint64 overflow";
                return false;
            }
            result = XenoValue::makeUInt64(n);
            return true;
        }
        int64_t x = a.type == TYPE_INT ? a.int_val : a.int64_val, y = b.type == TYPE_INT ? b.int_val : b.int64_val, n = 0;
        if (compare) {
            bool yes = op == OP_EQ    ? x == y
                       : op == OP_NEQ ? x != y
                       : op == OP_LT  ? x < y
                       : op == OP_GT  ? x > y
                       : op == OP_LTE ? x <= y
                                      : x >= y;
            result = XenoValue::makeBool(yes);
            return true;
        }
        bool overflow = false;
        if (op == OP_ADD)
            overflow = __builtin_add_overflow(x, y, &n);
        else if (op == OP_SUB)
            overflow = __builtin_sub_overflow(x, y, &n);
        else if (op == OP_MUL)
            overflow = __builtin_mul_overflow(x, y, &n);
        else if (op == OP_DIV || op == OP_MOD) {
            if (!y) {
                error = "Division by zero";
                return false;
            }
            if (x == INT64_MIN && y == -1) {
                if (op == OP_MOD)
                    n = 0;
                else
                    overflow = true;
            } else
                n = op == OP_DIV ? x / y : x % y;
        } else if (op == OP_POW) {
            if (y < 0) {
                error = "Integer exponent must be nonnegative";
                return false;
            }
            n = 1;
            while (y && !overflow) {
                if (y & 1)
                    overflow = __builtin_mul_overflow(n, x, &n);
                y >>= 1;
                if (y)
                    overflow |= __builtin_mul_overflow(x, x, &x);
            }
        } else {
            error = "Unsupported numeric operator";
            return false;
        }
        if (overflow) {
            error = "int64 overflow";
            return false;
        }
        result = XenoValue::makeInt64(n);
        return true;
    }
    // A wide integer mixed with a floating value must be converted explicitly to avoid silent precision loss.
    if ((integer(a) && xenoWide(a.type)) || (integer(b) && xenoWide(b.type))) {
        error = "Convert wide integers explicitly before floating arithmetic";
        return false;
    }
    double x = static_cast<double>(number(a)), y = static_cast<double>(number(b)), n = 0;
    if (compare) {
        bool yes = op == OP_EQ    ? x == y
                   : op == OP_NEQ ? x != y
                   : op == OP_LT  ? x < y
                   : op == OP_GT  ? x > y
                   : op == OP_LTE ? x <= y
                                  : x >= y;
        result = XenoValue::makeBool(yes);
        return true;
    }
    if (op == OP_ADD)
        n = x + y;
    else if (op == OP_SUB)
        n = x - y;
    else if (op == OP_MUL)
        n = x * y;
    else if (op == OP_DIV) {
        if (y == 0) {
            error = "Division by zero";
            return false;
        }
        n = x / y;
    } else if (op == OP_POW)
        n = std::pow(x, y);
    else {
        error = "Integer operands required";
        return false;
    }
    if (!std::isfinite(n)) {
        error = "Floating overflow or domain error";
        return false;
    }
    result = XenoValue::makeDouble(n);
    return true;
}

bool xenoDecodeString(const String& quoted, String& value) {
    value = "";
    if (quoted.length() < 2 || quoted[0] != '"' || quoted[quoted.length() - 1] != '"')
        return false;
    for (size_t i = 1; i + 1 < quoted.length(); ++i) {
        char c = quoted[i];
        if (c == '\\') {
            if (++i + 1 >= quoted.length())
                return false;
            char next = quoted[i];
            switch (next) {
                case 'n':
                    c = '\n';
                    break;
                case 'r':
                    c = '\r';
                    break;
                case 't':
                    c = '\t';
                    break;
                case '0':
                    c = '\0';
                    break;
                case '\\':
                    c = '\\';
                    break;
                case '"':
                    c = '"';
                    break;
                default:
                    return false;
            }
        } else if (c == '"')
            return false;
        value += c;
    }
    return true;
}
