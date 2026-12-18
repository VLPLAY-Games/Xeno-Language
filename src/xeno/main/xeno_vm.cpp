/*
 * Copyright 2025 VL_PLAY Games
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "xeno_vm.h"

#include <algorithm>
#include <limits>
#include <map>
#include <utility>
#include <vector>

#include "../debug/xeno_debug_tools.h"
#include "../runtime/xeno_types.h"

// ------------------------------------------------------------------
// Инициализация диспетчерской таблицы
// ------------------------------------------------------------------
void XenoVM::initializeDispatchTable() {
    for (int i = 0; i < 256; i++) {
        dispatch_table[i] = nullptr;
    }

    dispatch_table[OP_SC_AND] = &XenoVM::handleSHORT_CIRCUIT;
    dispatch_table[OP_SC_OR] = &XenoVM::handleSHORT_CIRCUIT;
    dispatch_table[OP_TO_BOOL] = &XenoVM::handleSHORT_CIRCUIT;
    dispatch_table[OP_PUSH_VALUE] = &XenoVM::handleVALUE;
    dispatch_table[OP_CAST] = &XenoVM::handleVALUE;
    dispatch_table[OP_FIELD_GET] = &XenoVM::handleFIELD;
    dispatch_table[OP_FIELD_SET] = &XenoVM::handleFIELD;
    dispatch_table[OP_NOP] = &XenoVM::handleNOP;
    dispatch_table[OP_PRINT] = &XenoVM::handlePRINT;
    dispatch_table[OP_LED_ON] = &XenoVM::handleLED_ON;
    dispatch_table[OP_LED_OFF] = &XenoVM::handleLED_OFF;
    dispatch_table[OP_DELAY] = &XenoVM::handleDELAY;
    dispatch_table[OP_PUSH] = &XenoVM::handlePUSH;
    dispatch_table[OP_POP] = &XenoVM::handlePOP;
    dispatch_table[OP_ADD] = &XenoVM::handleBINARY_OP;
    dispatch_table[OP_SUB] = &XenoVM::handleBINARY_OP;
    dispatch_table[OP_MUL] = &XenoVM::handleBINARY_OP;
    dispatch_table[OP_DIV] = &XenoVM::handleBINARY_OP;
    dispatch_table[OP_MOD] = &XenoVM::handleBINARY_OP;
    dispatch_table[OP_POW] = &XenoVM::handleBINARY_OP;
    dispatch_table[OP_JUMP] = &XenoVM::handleJUMP;
    dispatch_table[OP_JUMP_IF] = &XenoVM::handleJUMP_IF;
    dispatch_table[OP_PRINT_NUM] = &XenoVM::handlePRINT_NUM;
    dispatch_table[OP_STORE] = &XenoVM::handleSTORE;
    dispatch_table[OP_LOAD] = &XenoVM::handleLOAD;
    dispatch_table[OP_INPUT] = &XenoVM::handleINPUT;
    dispatch_table[OP_EQ] = &XenoVM::handleEQ;
    dispatch_table[OP_NEQ] = &XenoVM::handleNEQ;
    dispatch_table[OP_LT] = &XenoVM::handleLT;
    dispatch_table[OP_GT] = &XenoVM::handleGT;
    dispatch_table[OP_LTE] = &XenoVM::handleLTE;
    dispatch_table[OP_GTE] = &XenoVM::handleGTE;
    dispatch_table[OP_PUSH_FLOAT] = &XenoVM::handlePUSH_FLOAT;
    dispatch_table[OP_PUSH_STRING] = &XenoVM::handlePUSH_STRING;
    dispatch_table[OP_PUSH_BOOL] = &XenoVM::handlePUSH_BOOL;
    dispatch_table[OP_HALT] = &XenoVM::handleHALT;

    // Новые
    dispatch_table[OP_AND] = &XenoVM::handleAND;
    dispatch_table[OP_OR] = &XenoVM::handleOR;
    dispatch_table[OP_NOT] = &XenoVM::handleNOT;
    dispatch_table[OP_NEG] = &XenoVM::handleNEG;
    dispatch_table[OP_ARRAY_NEW] = &XenoVM::handleARRAY_NEW;
    dispatch_table[OP_ARRAY_GET] = &XenoVM::handleARRAY_GET;
    dispatch_table[OP_ARRAY_SET] = &XenoVM::handleARRAY_SET;
    dispatch_table[OP_ARRAY_LEN] = &XenoVM::handleARRAY_LEN;
    dispatch_table[OP_ANALOG_READ] = &XenoVM::handleANALOG_READ;
    dispatch_table[OP_ANALOG_WRITE] = &XenoVM::handleANALOG_WRITE;
    dispatch_table[OP_DIGITAL_READ] = &XenoVM::handleDIGITAL_READ;
    dispatch_table[OP_CONVERT_TO_FLOAT] = &XenoVM::handleCONVERT_TO_FLOAT;

    // Функции
    dispatch_table[OP_NATIVE_CALL] = &XenoVM::handleNATIVE_CALL;
    dispatch_table[OP_CALL] = &XenoVM::handleCALL;
    dispatch_table[OP_RETURN] = &XenoVM::handleRETURN;
}

// ------------------------------------------------------------------
// Конструктор, деструктор, resetState
// ------------------------------------------------------------------
XenoVM::XenoVM(XenoSecurityConfig& config) : security_config(config), security(config), max_stack_size(config.getMaxStackSize()) {
    initializeDispatchTable();

    stack = new XenoValue[max_stack_size];

    resetState();
    program.reserve(128);
    string_table.reserve(32);
}

XenoVM::~XenoVM() {
    delete[] stack;
}

void XenoVM::resetState() {
    program_counter = 0;
    stack_pointer = 0;
    running = false;
    runtime_error = false;
    sleeping = waiting_input = main_finished = false;
    input_buffer = "";
    timers.clear();
    event_handlers.clear();
    live_arrays.clear();
    live_strings.clear();
    program_strings.clear();
    memory_peak = 0;
    transient_bytes = 0;
    next_timer = 1;
    instruction_count = 0;
    segment_instructions = 0;
    native_roots.clear();
    program.clear();
    string_table.clear();
    iteration_count = 0;
    max_instructions = security_config.getCurrentMaxInstructions();
    variables.clear();
    string_lookup.clear();
    arrays.clear();
    buffers.clear();
    records.clear();
    live_buffers.clear();
    live_records.clear();
    call_stack.clear();
    function_table.clear();
}

// ------------------------------------------------------------------
// Установка таблицы функций
// ------------------------------------------------------------------
void XenoVM::setFunctionTable(const std::map<String, FunctionInfo>& functions) {
    function_table = functions;
}

// ------------------------------------------------------------------
// Вспомогательные методы (без изменений)
// ------------------------------------------------------------------
String XenoVM::convertToString(const XenoValue& val) {
    switch (val.type) {
        case TYPE_INT:
            return String(val.int_val);
        case TYPE_FLOAT:
            return String(val.float_val, 3);
        case TYPE_STRING:
            return string_table[val.string_index];
        case TYPE_BOOL:
            return val.bool_val ? "true" : "false";
        case TYPE_ARRAY:
            return "[array]";
        case TYPE_BUFFER:
            return "[buffer]";
        case TYPE_OBJECT:
            return "[record]";
        case TYPE_NULL:
            return "null";
        case TYPE_VOID:
            return "void";
        case TYPE_INT64:
        case TYPE_UINT64:
        case TYPE_DOUBLE:
            return xenoNumberString(val);
        default:
            return String();
    }
}

float XenoVM::toFloat(const XenoValue& v) {
    return (v.type == TYPE_INT) ? static_cast<float>(v.int_val) : v.float_val;
}

bool XenoVM::Push(const XenoValue& value) {
    if (stack_pointer >= max_stack_size) {
        runtime_error = true;
        running = false;
        Serial.println("CRITICAL ERROR: Stack overflow - terminating execution");
        return false;
    }
    stack[stack_pointer++] = value;
    return true;
}

bool XenoVM::Pop(XenoValue& value) {
    if (stack_pointer <= (call_stack.empty() ? 0 : call_stack.back().stack_base)) {
        runtime_error = true;
        running = false;
        Serial.println("CRITICAL ERROR: Stack underflow - terminating execution");
        return false;
    }
    value = stack[--stack_pointer];
    return true;
}

bool XenoVM::PopTwo(XenoValue& a, XenoValue& b) {
    if (stack_pointer - (call_stack.empty() ? 0 : call_stack.back().stack_base) < 2) {
        runtime_error = true;
        running = false;
        Serial.println("CRITICAL ERROR: Stack underflow in binary operation - terminating execution");
        return false;
    }
    b = stack[--stack_pointer];
    a = stack[--stack_pointer];
    return true;
}

bool XenoVM::Peek(XenoValue& value) {
    if (stack_pointer <= (call_stack.empty() ? 0 : call_stack.back().stack_base)) {
        runtime_error = true;
        running = false;
        Serial.println("CRITICAL ERROR: Stack underflow in peek - terminating execution");
        return false;
    }
    value = stack[stack_pointer - 1];
    return true;
}

// Арифметика (без изменений)
bool XenoVM::Add(int32_t a, int32_t b, int32_t& result) {
    if ((b > 0 && a > std::numeric_limits<int32_t>::max() - b) || (b < 0 && a < std::numeric_limits<int32_t>::min() - b)) {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: Integer overflow in addition");
        return false;
    }
    result = a + b;
    return true;
}

bool XenoVM::Sub(int32_t a, int32_t b, int32_t& result) {
    if ((b > 0 && a < std::numeric_limits<int32_t>::min() + b) || (b < 0 && a > std::numeric_limits<int32_t>::max() + b)) {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: Integer overflow in subtraction");
        return false;
    }
    result = a - b;
    return true;
}

bool XenoVM::Mul(int32_t a, int32_t b, int32_t& result) {
    if (a == 0 || b == 0) {
        result = 0;
        return true;
    }

    if (a > 0) {
        if (b > 0) {
            if (a > std::numeric_limits<int32_t>::max() / b)
                return false;
        } else {
            if (b < std::numeric_limits<int32_t>::min() / a)
                return false;
        }
    } else {
        if (b > 0) {
            if (a < std::numeric_limits<int32_t>::min() / b)
                return false;
        } else {
            if (a < std::numeric_limits<int32_t>::max() / b)
                return false;
        }
    }

    result = a * b;
    return true;
}

bool XenoVM::Pow(int32_t base, int32_t exponent, int32_t& result) {
    if (exponent < 0)
        return false;
    if (exponent == 0) {
        result = 1;
        return true;
    }
    if (base == 0) {
        result = 0;
        return true;
    }

    result = 1;
    while (exponent > 0) {
        if ((exponent & 1) && !Mul(result, base, result))
            return false;
        exponent >>= 1;
        if (exponent && !Mul(base, base, base))
            return false;
    }
    return true;
}

bool XenoVM::Mod(int32_t a, int32_t b, int32_t& result) {
    if (b == 0) {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: Modulo by zero");
        return false;
    }

    if (a == std::numeric_limits<int32_t>::min() && b == -1) {
        result = 0;
        return true;
    }

    result = a % b;
    return true;
}

XenoValue XenoVM::convertToFloat(const XenoValue& val) {
    if (val.type == TYPE_FLOAT)
        return val;
    if (val.type == TYPE_INT) {
        return XenoValue::makeFloat(static_cast<float>(val.int_val));
    }
    return XenoValue::makeFloat(0.0f);
}

bool XenoVM::bothNumeric(const XenoValue& a, const XenoValue& b) {
    return (a.type == TYPE_INT || a.type == TYPE_FLOAT) && (b.type == TYPE_INT || b.type == TYPE_FLOAT);
}

XenoValue XenoVM::performAddition(const XenoValue& a, const XenoValue& b) {
    if (a.type == TYPE_STRING || b.type == TYPE_STRING) {
        String str_a = convertToString(a);
        String str_b = convertToString(b);
        size_t length = str_a.length() + str_b.length();
        if (length > security_config.getMaxStringLength() || !checkMemory(4 * length + 128)) {
            fail("String result exceeds budget");
            return XenoValue();
        }
        String combined = str_a + str_b;
        uint16_t combined_index = addString(combined);
        return XenoValue::makeString(combined_index);
    }

    if (bothNumeric(a, b)) {
        if (a.type == TYPE_FLOAT || b.type == TYPE_FLOAT) {
            float a_val = toFloat(a);
            float b_val = toFloat(b);
            return XenoValue::makeFloat(a_val + b_val);
        } else {
            int32_t result;
            if (Add(a.int_val, b.int_val, result)) {
                return XenoValue::makeInt(result);
            } else {
                runtime_error = true;
                running = false;
                Serial.println("ERROR: Invalid or overflowing arithmetic operation");
                return XenoValue::makeInt(0);
            }
        }
    }

    return XenoValue::makeInt(0);
}

XenoValue XenoVM::performSubtraction(const XenoValue& a, const XenoValue& b) {
    if (bothNumeric(a, b)) {
        if (a.type == TYPE_FLOAT || b.type == TYPE_FLOAT) {
            float a_val = toFloat(a);
            float b_val = toFloat(b);
            return XenoValue::makeFloat(a_val - b_val);
        } else {
            int32_t result;
            if (Sub(a.int_val, b.int_val, result)) {
                return XenoValue::makeInt(result);
            } else {
                runtime_error = true;
                running = false;
                Serial.println("ERROR: Invalid or overflowing arithmetic operation");
                return XenoValue::makeInt(0);
            }
        }
    }
    return XenoValue::makeInt(0);
}

XenoValue XenoVM::performMultiplication(const XenoValue& a, const XenoValue& b) {
    if (bothNumeric(a, b)) {
        if (a.type == TYPE_FLOAT || b.type == TYPE_FLOAT) {
            float a_val = toFloat(a);
            float b_val = toFloat(b);
            return XenoValue::makeFloat(a_val * b_val);
        } else {
            int32_t result;
            if (Mul(a.int_val, b.int_val, result)) {
                return XenoValue::makeInt(result);
            } else {
                runtime_error = true;
                running = false;
                Serial.println("ERROR: Invalid or overflowing arithmetic operation");
                return XenoValue::makeInt(0);
            }
        }
    }
    return XenoValue::makeInt(0);
}

XenoValue XenoVM::performDivision(const XenoValue& a, const XenoValue& b) {
    if (bothNumeric(a, b)) {
        if (a.type == TYPE_FLOAT || b.type == TYPE_FLOAT) {
            float a_val = toFloat(a);
            float b_val = toFloat(b);

            if (b_val != 0.0f) {
                return XenoValue::makeFloat(a_val / b_val);
            }
            runtime_error = true;
            running = false;
            Serial.println("ERROR: Division by zero");
            return XenoValue::makeFloat(0.0f);
        } else {
            if (b.int_val != 0) {
                if (a.int_val == std::numeric_limits<int32_t>::min() && b.int_val == -1) {
                    runtime_error = true;
                    running = false;
                    Serial.println("ERROR: Integer overflow in division");
                    return XenoValue::makeInt(0);
                }
                return XenoValue::makeInt(a.int_val / b.int_val);
            } else {
                runtime_error = true;
                running = false;
                Serial.println("ERROR: Division by zero");
                return XenoValue::makeInt(0);
            }
        }
    }
    return XenoValue::makeInt(0);
}

XenoValue XenoVM::performModulo(const XenoValue& a, const XenoValue& b) {
    if (a.type == TYPE_INT && b.type == TYPE_INT) {
        int32_t result;
        if (Mod(a.int_val, b.int_val, result)) {
            return XenoValue::makeInt(result);
        } else {
            return XenoValue::makeInt(0);
        }
    } else {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: Modulo requires integer operands");
        return XenoValue::makeInt(0);
    }
}

XenoValue XenoVM::performPower(const XenoValue& a, const XenoValue& b) {
    if (bothNumeric(a, b)) {
        if (a.type == TYPE_FLOAT || b.type == TYPE_FLOAT) {
            float a_val = toFloat(a);
            float b_val = toFloat(b);
            return XenoValue::makeFloat(pow(a_val, b_val));
        } else {
            int32_t result;
            if (Pow(a.int_val, b.int_val, result)) {
                return XenoValue::makeInt(result);
            } else {
                runtime_error = true;
                running = false;
                Serial.println("ERROR: Invalid or overflowing arithmetic operation");
                return XenoValue::makeInt(0);
            }
        }
    }
    return XenoValue::makeInt(0);
}

bool XenoVM::performComparison(const XenoValue& a, const XenoValue& b, uint8_t op) {
    if (xenoNumeric(a.type) && xenoNumeric(b.type) && (xenoWide(a.type) || xenoWide(b.type))) {
        XenoValue result;
        String error;
        if (!xenoNumericOp(a, b, op, result, error)) {
            fail(error.c_str());
            return false;
        }
        return result.bool_val;
    }
    if (a.type == TYPE_NULL || b.type == TYPE_NULL)
        return op == OP_EQ ? a.type == b.type : op == OP_NEQ && a.type != b.type;
    if (a.type == b.type && (a.type == TYPE_BUFFER || a.type == TYPE_OBJECT || a.type == TYPE_ARRAY))
        return op == OP_EQ ? a.object_index == b.object_index : op == OP_NEQ && a.object_index != b.object_index;
    if (a.type != b.type) {
        if (bothNumeric(a, b)) {
            float a_val = toFloat(a);
            float b_val = toFloat(b);

            switch (op) {
                case OP_EQ:
                    return a_val == b_val;
                case OP_NEQ:
                    return a_val != b_val;
                case OP_LT:
                    return a_val < b_val;
                case OP_GT:
                    return a_val > b_val;
                case OP_LTE:
                    return a_val <= b_val;
                case OP_GTE:
                    return a_val >= b_val;
                default:
                    return false;
            }
        }
        switch (op) {
            case OP_EQ:
                return false;
            case OP_NEQ:
                return true;
            default:
                return false;
        }
    }

    switch (a.type) {
        case TYPE_INT:
            switch (op) {
                case OP_EQ:
                    return a.int_val == b.int_val;
                case OP_NEQ:
                    return a.int_val != b.int_val;
                case OP_LT:
                    return a.int_val < b.int_val;
                case OP_GT:
                    return a.int_val > b.int_val;
                case OP_LTE:
                    return a.int_val <= b.int_val;
                case OP_GTE:
                    return a.int_val >= b.int_val;
                default:
                    return false;
            }
            break;

        case TYPE_FLOAT:
            switch (op) {
                case OP_EQ:
                    return fabs(a.float_val - b.float_val) < 0.0001f;
                case OP_NEQ:
                    return fabs(a.float_val - b.float_val) >= 0.0001f;
                case OP_LT:
                    return a.float_val < b.float_val;
                case OP_GT:
                    return a.float_val > b.float_val;
                case OP_LTE:
                    return a.float_val <= b.float_val;
                case OP_GTE:
                    return a.float_val >= b.float_val;
                default:
                    return false;
            }
            break;

        case TYPE_STRING: {
            const String& str_a = string_table[a.string_index];
            const String& str_b = string_table[b.string_index];
            int comparison = str_a.compareTo(str_b);

            switch (op) {
                case OP_EQ:
                    return comparison == 0;
                case OP_NEQ:
                    return comparison != 0;
                case OP_LT:
                    return comparison < 0;
                case OP_GT:
                    return comparison > 0;
                case OP_LTE:
                    return comparison <= 0;
                case OP_GTE:
                    return comparison >= 0;
                default:
                    return false;
            }
            break;
        }

        case TYPE_BOOL:
            switch (op) {
                case OP_EQ:
                    return a.bool_val == b.bool_val;
                case OP_NEQ:
                    return a.bool_val != b.bool_val;
                case OP_LT:
                    return a.bool_val < b.bool_val;
                case OP_GT:
                    return a.bool_val > b.bool_val;
                case OP_LTE:
                    return a.bool_val <= b.bool_val;
                case OP_GTE:
                    return a.bool_val >= b.bool_val;
                default:
                    return false;
            }
            break;

        default:
            return false;
    }
}

uint16_t XenoVM::addString(const String& str) {
    String safe_str = str;
    if (str.length() > security_config.getMaxStringLength()) {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: String too long");
        return 0;
    }

    auto it = string_lookup.find(safe_str);
    if (it != string_lookup.end()) {
        return it->second;
    }

    for (size_t i = 0; i < string_table.size(); ++i) {
        if (live_strings[i] && string_table[i] == safe_str) {
            string_lookup[safe_str] = i;
            return i;
        }
    }

    if (string_table.size() >= 65535) {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: String table overflow");
        return 0;
    }

    if (!checkMemory(2 * str.length() + sizeof(String) * (string_table.capacity() + 2) + 256))
        return 0;
    for (size_t i = 0; i < string_table.size(); ++i) {
        if (!live_strings[i]) {
            string_table[i] = safe_str;
            live_strings[i] = true;
            string_lookup[safe_str] = i;
            return i;
        }
    }
    string_table.push_back(safe_str);
    live_strings.push_back(true);
    program_strings.push_back(false);
    uint16_t new_index = string_table.size() - 1;
    string_lookup[safe_str] = new_index;
    return new_index;
}

bool XenoVM::isInteger(const String& str) {
    if (str.isEmpty())
        return false;
    const char* cstr = str.c_str();
    size_t start = 0;
    if (cstr[0] == '-')
        start = 1;
    if (start == str.length())
        return false;
    for (size_t i = start; i < str.length(); ++i) {
        if (!isdigit(cstr[i]))
            return false;
    }
    return true;
}

bool XenoVM::isFloat(const String& str) {
    if (str.isEmpty())
        return false;
    const char* cstr = str.c_str();
    bool has_decimal = false;
    size_t start = 0;
    if (cstr[0] == '-')
        start = 1;
    if (start == str.length())
        return false;
    for (size_t i = start; i < str.length(); ++i) {
        if (cstr[i] == '.') {
            if (has_decimal)
                return false;
            has_decimal = true;
        } else if (!isdigit(cstr[i])) {
            return false;
        }
    }
    return has_decimal;
}

bool XenoVM::isBool(const String& str) {
    return str == "true" || str == "false";
}

// ------------------------------------------------------------------
// Обработчики инструкций
// ------------------------------------------------------------------

void XenoVM::handleNOP(const XenoInstruction& instr) { /* Do nothing */ }

void XenoVM::handlePRINT(const XenoInstruction& instr) {
    if (instr.arg1 < string_table.size()) {
        Serial.println(string_table[instr.arg1]);
    } else {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: Invalid string index");
    }
}

void XenoVM::handleLED_ON(const XenoInstruction& instr) {
    if (!security.isPinAllowed(instr.arg1)) {
        runtime_error = true;
        running = false;
        Serial.print("ERROR: Pin not allowed: ");
        Serial.println(instr.arg1);
        return;
    }
    pinMode(instr.arg1, OUTPUT);
    digitalWrite(instr.arg1, HIGH);
    Serial.print("LED ON pin ");
    Serial.println(instr.arg1);
}

void XenoVM::handleLED_OFF(const XenoInstruction& instr) {
    if (!security.isPinAllowed(instr.arg1)) {
        runtime_error = true;
        running = false;
        Serial.print("ERROR: Pin not allowed: ");
        Serial.println(instr.arg1);
        return;
    }
    pinMode(instr.arg1, OUTPUT);
    digitalWrite(instr.arg1, LOW);
    Serial.print("LED OFF pin ");
    Serial.println(instr.arg1);
}

void XenoVM::handleDELAY(const XenoInstruction& instr) {
    suspend(instr.arg1);
}

void XenoVM::handlePushOp(const XenoInstruction& instr, XenoDataType type) {
    XenoValue value;

    switch (type) {
        case TYPE_INT:
            value = XenoValue::makeInt(instr.arg1);
            break;
        case TYPE_FLOAT: {
            float fval;
            memcpy(&fval, &instr.arg1, sizeof(float));
            value = XenoValue::makeFloat(fval);
            break;
        }
        case TYPE_STRING:
            value = XenoValue::makeString(instr.arg1);
            break;
        case TYPE_BOOL:
            value = XenoValue::makeBool(instr.arg1);
            break;
        default:
            return;
    }

    if (!Push(value))
        return;
}

void XenoVM::handlePUSH(const XenoInstruction& instr) {
    handlePushOp(instr, TYPE_INT);
}
void XenoVM::handlePUSH_FLOAT(const XenoInstruction& instr) {
    handlePushOp(instr, TYPE_FLOAT);
}
void XenoVM::handlePUSH_STRING(const XenoInstruction& instr) {
    handlePushOp(instr, TYPE_STRING);
}
void XenoVM::handlePUSH_BOOL(const XenoInstruction& instr) {
    handlePushOp(instr, TYPE_BOOL);
}

void XenoVM::handlePOP(const XenoInstruction& instr) {
    XenoValue temp;
    if (!Pop(temp))
        return;
}

void XenoVM::handleBINARY_OP(const XenoInstruction& instr) {
    XenoValue a, b;
    if (!PopTwo(a, b))
        return;
    native_roots = {a, b};
    if ((xenoWide(a.type) || xenoWide(b.type)) && a.type != TYPE_STRING && b.type != TYPE_STRING) {
        XenoValue result;
        String error;
        if (!xenoNumericOp(a, b, instr.opcode, result, error))
            fail(error.c_str());
        else
            Push(result);
        native_roots.clear();
        return;
    }
    if (!(instr.opcode == OP_ADD && (a.type == TYPE_STRING || b.type == TYPE_STRING)) && !bothNumeric(a, b)) {
        Serial.println("ERROR: Numeric operands required");
        runtime_error = true;
        running = false;
        return;
    }

    XenoValue result;

    switch (instr.opcode) {
        case OP_ADD:
            result = performAddition(a, b);
            break;
        case OP_SUB:
            result = performSubtraction(a, b);
            break;
        case OP_MUL:
            result = performMultiplication(a, b);
            break;
        case OP_DIV:
            result = performDivision(a, b);
            break;
        case OP_MOD:
            result = performModulo(a, b);
            break;
        case OP_POW:
            result = performPower(a, b);
            break;
        default:
            return;
    }

    if (result.type == TYPE_FLOAT && !std::isfinite(result.float_val)) {
        Serial.println("ERROR: Floating-point domain error or overflow");
        runtime_error = true;
        running = false;
        return;
    }
    if (!runtime_error)
        Push(result);
    native_roots.clear();
}

void XenoVM::handleINPUT(const XenoInstruction& instr) {
    if (instr.arg1 >= string_table.size()) {
        fail("Invalid input variable");
        return;
    }
    input_variable = instr.arg1;
    input_started = clock_ms();
    input_buffer = "";
    waiting_input = true;
    Serial.print("INPUT ");
    Serial.print(string_table[instr.arg1]);
    Serial.print(": ");
}

void XenoVM::handleComparisonOp(const XenoInstruction& instr, uint8_t op) {
    XenoValue a, b;
    if (!PopTwo(a, b))
        return;

    bool result = performComparison(a, b, op);
    if (!Push(XenoValue::makeBool(result)))
        return;
}

void XenoVM::handleEQ(const XenoInstruction& instr) {
    handleComparisonOp(instr, OP_EQ);
}
void XenoVM::handleNEQ(const XenoInstruction& instr) {
    handleComparisonOp(instr, OP_NEQ);
}
void XenoVM::handleLT(const XenoInstruction& instr) {
    handleComparisonOp(instr, OP_LT);
}
void XenoVM::handleGT(const XenoInstruction& instr) {
    handleComparisonOp(instr, OP_GT);
}
void XenoVM::handleLTE(const XenoInstruction& instr) {
    handleComparisonOp(instr, OP_LTE);
}
void XenoVM::handleGTE(const XenoInstruction& instr) {
    handleComparisonOp(instr, OP_GTE);
}

void XenoVM::handlePRINT_NUM(const XenoInstruction& instr) {
    XenoValue val;
    if (!Pop(val))
        return;
    switch (val.type) {
        case TYPE_INT:
            Serial.println(val.int_val);
            break;
        case TYPE_FLOAT:
            Serial.println(val.float_val, 2);
            break;
        case TYPE_STRING:
            Serial.println(string_table[val.string_index]);
            break;
        case TYPE_BOOL:
            Serial.println(val.bool_val ? "true" : "false");
            break;
        case TYPE_ARRAY:
            Serial.println("[array]");
            break;
        default:
            Serial.println(convertToString(val));
            break;
    }
}

// ---- STORE с поддержкой локальных ----
void XenoVM::handleSTORE(const XenoInstruction& instr) {
    if (instr.arg1 >= string_table.size()) {
        fail("Invalid variable name index in STORE");
        return;
    }
    String name = string_table[instr.arg1];
    auto& target = call_stack.empty() ? variables : call_stack.back().locals;
    // Keep the value on the operand stack while GC can run during admission.
    if (target.find(name) == target.end() && !checkMemory(256 + name.length() * 2))
        return;
    XenoValue value;
    if (Pop(value))
        target[name] = value;
}

// ---- LOAD с поддержкой локальных ----
void XenoVM::handleLOAD(const XenoInstruction& instr) {
    if (instr.arg1 >= string_table.size()) {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: Invalid variable name index in LOAD");
        return;
    }
    String var_name = string_table[instr.arg1];

    // Сначала локальные
    if (!call_stack.empty()) {
        CallFrame& frame = call_stack.back();
        auto it = frame.locals.find(var_name);
        if (it != frame.locals.end()) {
            if (!Push(it->second))
                return;
            return;
        }
    }
    // Потом глобальные
    auto it = variables.find(var_name);
    if (it != variables.end()) {
        if (!Push(it->second))
            return;
    } else {
        runtime_error = true;
        running = false;
        Serial.print("ERROR: Variable not found: ");
        Serial.println(var_name);
        if (!Push(XenoValue::makeInt(0)))
            return;
    }
}

void XenoVM::handleJUMP(const XenoInstruction& instr) {
    if (instr.arg1 < program.size()) {
        program_counter = instr.arg1;
    } else {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: Jump to invalid address");
        return;
    }
}

void XenoVM::handleJUMP_IF(const XenoInstruction& instr) {
    XenoValue condition_val;
    if (!Pop(condition_val))
        return;

    int condition = 0;
    switch (condition_val.type) {
        case TYPE_INT:
            condition = (condition_val.int_val != 0);
            break;
        case TYPE_FLOAT:
            condition = (condition_val.float_val != 0.0f);
            break;
        case TYPE_STRING:
            condition = !string_table[condition_val.string_index].isEmpty();
            break;
        case TYPE_BOOL:
            condition = condition_val.bool_val;
            break;
        case TYPE_ARRAY:
            condition = true;
            break;
    }

    condition = truthy(condition_val);
    if (!condition && instr.arg1 < program.size()) {
        program_counter = instr.arg1;
    }
}

void XenoVM::handleHALT(const XenoInstruction& instr) {
    if (instr.arg1 || !call_stack.empty()) {
        running = false;
        main_finished = true;
        timers.clear();
        event_handlers.clear();
        call_stack.clear();
        sleeping = waiting_input = false;
        return;
    }
    main_finished = true;
    running = !event_handlers.empty() || !timers.empty();
}

// ---- НОВЫЕ ОБРАБОТЧИКИ (AND, OR, NOT, NEG, ARRAY_*, ANALOG_*, CONVERT) ----
bool XenoVM::truthy(const XenoValue& value) const {
    switch (value.type) {
        case TYPE_INT:
            return value.int_val != 0;
        case TYPE_FLOAT:
            return value.float_val != 0;
        case TYPE_BOOL:
            return value.bool_val;
        case TYPE_STRING:
            return value.string_index < string_table.size() && !string_table[value.string_index].isEmpty();
        case TYPE_ARRAY:
        case TYPE_BUFFER:
        case TYPE_OBJECT:
            return true;
        case TYPE_INT64:
            return value.int64_val != 0;
        case TYPE_UINT64:
            return value.uint64_val != 0;
        case TYPE_DOUBLE:
            return value.double_val != 0;
        case TYPE_NULL:
        case TYPE_VOID:
            return false;
        default:
            return false;
    }
}

void XenoVM::handleSHORT_CIRCUIT(const XenoInstruction& instr) {
    XenoValue value;
    if (!Pop(value))
        return;
    bool result = truthy(value);
    if (instr.opcode == OP_TO_BOOL) {
        Push(XenoValue::makeBool(result));
        return;
    }
    if ((instr.opcode == OP_SC_AND && !result) || (instr.opcode == OP_SC_OR && result)) {
        Push(XenoValue::makeBool(result));
        program_counter = instr.arg1;
    }
}

void XenoVM::handleAND(const XenoInstruction& instr) {
    XenoValue a, b;
    if (!PopTwo(a, b))
        return;
    bool ba = false, bb = false;
    switch (a.type) {
        case TYPE_INT:
            ba = (a.int_val != 0);
            break;
        case TYPE_FLOAT:
            ba = (a.float_val != 0.0f);
            break;
        case TYPE_BOOL:
            ba = a.bool_val;
            break;
        case TYPE_STRING:
            ba = !string_table[a.string_index].isEmpty();
            break;
        case TYPE_ARRAY:
            ba = true;
            break;
    }
    switch (b.type) {
        case TYPE_INT:
            bb = (b.int_val != 0);
            break;
        case TYPE_FLOAT:
            bb = (b.float_val != 0.0f);
            break;
        case TYPE_BOOL:
            bb = b.bool_val;
            break;
        case TYPE_STRING:
            bb = !string_table[b.string_index].isEmpty();
            break;
        case TYPE_ARRAY:
            bb = true;
            break;
    }
    bool result = ba && bb;
    if (!Push(XenoValue::makeBool(result)))
        return;
}

void XenoVM::handleOR(const XenoInstruction& instr) {
    XenoValue a, b;
    if (!PopTwo(a, b))
        return;
    bool ba = false, bb = false;
    switch (a.type) {
        case TYPE_INT:
            ba = (a.int_val != 0);
            break;
        case TYPE_FLOAT:
            ba = (a.float_val != 0.0f);
            break;
        case TYPE_BOOL:
            ba = a.bool_val;
            break;
        case TYPE_STRING:
            ba = !string_table[a.string_index].isEmpty();
            break;
        case TYPE_ARRAY:
            ba = true;
            break;
    }
    switch (b.type) {
        case TYPE_INT:
            bb = (b.int_val != 0);
            break;
        case TYPE_FLOAT:
            bb = (b.float_val != 0.0f);
            break;
        case TYPE_BOOL:
            bb = b.bool_val;
            break;
        case TYPE_STRING:
            bb = !string_table[b.string_index].isEmpty();
            break;
        case TYPE_ARRAY:
            bb = true;
            break;
    }
    bool result = ba || bb;
    if (!Push(XenoValue::makeBool(result)))
        return;
}

void XenoVM::handleNOT(const XenoInstruction& instr) {
    XenoValue a;
    if (!Peek(a))
        return;
    bool ba = false;
    switch (a.type) {
        case TYPE_INT:
            ba = (a.int_val != 0);
            break;
        case TYPE_FLOAT:
            ba = (a.float_val != 0.0f);
            break;
        case TYPE_BOOL:
            ba = a.bool_val;
            break;
        case TYPE_STRING:
            ba = !string_table[a.string_index].isEmpty();
            break;
        case TYPE_ARRAY:
            ba = true;
            break;
    }
    stack[stack_pointer - 1] = XenoValue::makeBool(!truthy(a));
}

void XenoVM::handleNEG(const XenoInstruction& instr) {
    XenoValue a;
    if (!Peek(a))
        return;
    if (a.type == TYPE_INT64) {
        if (a.int64_val == INT64_MIN) {
            fail("int64 negation overflow");
            return;
        }
        stack[stack_pointer - 1] = XenoValue::makeInt64(-a.int64_val);
        return;
    }
    if (a.type == TYPE_DOUBLE) {
        stack[stack_pointer - 1] = XenoValue::makeDouble(-a.double_val);
        return;
    }
    if (a.type == TYPE_INT) {
        if (a.int_val == std::numeric_limits<int32_t>::min()) {
            runtime_error = true;
            running = false;
            Serial.println("ERROR: Integer overflow in negation");
            stack[stack_pointer - 1] = XenoValue::makeInt(0);
            return;
        }
        stack[stack_pointer - 1] = XenoValue::makeInt(-a.int_val);
    } else if (a.type == TYPE_FLOAT) {
        stack[stack_pointer - 1] = XenoValue::makeFloat(-a.float_val);
    } else {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: Negation requires numeric operand");
        stack[stack_pointer - 1] = XenoValue::makeInt(0);
    }
}

void XenoVM::handleARRAY_NEW(const XenoInstruction& instr) {
    XenoValue sizeVal;
    if (!Pop(sizeVal))
        return;
    if (sizeVal.type != TYPE_INT) {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: Array size must be integer");
        return;
    }
    int size = sizeVal.int_val;
    if (size < 0 || size > 1024) {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: Invalid array size");
        return;
    }
    XenoValue value = makeArray(size);
    if (!runtime_error)
        Push(value);
}

void XenoVM::handleARRAY_GET(const XenoInstruction& instr) {
    XenoValue idxVal, arrVal;
    if (!Pop(idxVal))
        return;
    if (!Pop(arrVal))
        return;
    if (arrVal.type != TYPE_ARRAY) {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: ARRAY_GET on non-array");
        return;
    }
    if (idxVal.type != TYPE_INT) {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: Array index must be integer");
        return;
    }
    uint16_t arrIdx = arrVal.array_index;
    if (arrIdx >= arrays.size()) {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: Invalid array reference");
        return;
    }
    int index = idxVal.int_val;
    if (index < 0 || index >= static_cast<int>(arrays[arrIdx].size())) {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: Array index out of bounds");
        return;
    }
    XenoValue elem = arrays[arrIdx][index];
    if (!Push(elem))
        return;
}

void XenoVM::handleARRAY_SET(const XenoInstruction& instr) {
    XenoValue val, idxVal, arrVal;
    if (!Pop(val))
        return;
    if (!Pop(idxVal))
        return;
    if (!Pop(arrVal))
        return;
    if (arrVal.type != TYPE_ARRAY) {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: ARRAY_SET on non-array");
        return;
    }
    if (idxVal.type != TYPE_INT) {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: Array index must be integer");
        return;
    }
    uint16_t arrIdx = arrVal.array_index;
    if (arrIdx >= arrays.size()) {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: Invalid array reference");
        return;
    }
    int index = idxVal.int_val;
    if (index < 0 || index >= static_cast<int>(arrays[arrIdx].size())) {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: Array index out of bounds");
        return;
    }
    arrays[arrIdx][index] = val;
}

void XenoVM::handleARRAY_LEN(const XenoInstruction& instr) {
    XenoValue arrVal;
    if (!Peek(arrVal))
        return;
    if (arrVal.type != TYPE_ARRAY) {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: ARRAY_LEN on non-array");
        return;
    }
    uint16_t arrIdx = arrVal.array_index;
    if (arrIdx >= arrays.size()) {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: Invalid array reference");
        return;
    }
    int len = arrays[arrIdx].size();
    stack[stack_pointer - 1] = XenoValue::makeInt(len);
}

void XenoVM::handleANALOG_READ(const XenoInstruction& instr) {
    if (!security.isPinAllowed(instr.arg1)) {
        runtime_error = true;
        running = false;
        Serial.print("ERROR: Pin not allowed: ");
        Serial.println(instr.arg1);
        return;
    }
    int val = analogRead(instr.arg1);
    if (!Push(XenoValue::makeInt(val)))
        return;
}

void XenoVM::handleANALOG_WRITE(const XenoInstruction& instr) {
    if (!security.isPinAllowed(instr.arg1)) {
        runtime_error = true;
        running = false;
        Serial.print("ERROR: Pin not allowed: ");
        Serial.println(instr.arg1);
        return;
    }
    XenoValue val;
    if (!Pop(val))
        return;
    int analogVal = 0;
    if (val.type == TYPE_INT) {
        analogVal = val.int_val;
    } else if (val.type == TYPE_FLOAT) {
        analogVal = static_cast<int>(val.float_val);
    } else {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: analogWrite value must be numeric");
        return;
    }
    if (analogVal < 0 || analogVal > 255) {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: analogWrite value out of range (0-255)");
        return;
    }
    analogWrite(instr.arg1, analogVal);
}

void XenoVM::handleDIGITAL_READ(const XenoInstruction& instr) {
    if (!security.isPinAllowed(instr.arg1)) {
        runtime_error = true;
        running = false;
        Serial.print("ERROR: Pin not allowed: ");
        Serial.println(instr.arg1);
        return;
    }
    int val = digitalRead(instr.arg1);
    if (!Push(XenoValue::makeInt(val)))
        return;
}

void XenoVM::handleCONVERT_TO_FLOAT(const XenoInstruction& instr) {
    XenoValue val;
    if (!Peek(val))
        return;
    if (val.type == TYPE_INT) {
        float f = static_cast<float>(val.int_val);
        stack[stack_pointer - 1] = XenoValue::makeFloat(f);
    } else if (val.type == TYPE_FLOAT) {
        // уже float
    } else {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: Cannot convert to float");
    }
}

// ---- ОБРАБОТЧИК OP_CALL ----
void XenoVM::handleNATIVE_CALL(const XenoInstruction& instr) {
    if (instr.arg1 >= string_table.size()) {
        runtime_error = true;
        running = false;
        return;
    }
    auto found = native_functions.find(string_table[instr.arg1]);
    if (found == native_functions.end() || found->second.parameters.size() != instr.arg2 ||
        stack_pointer - (call_stack.empty() ? 0 : call_stack.back().stack_base) < instr.arg2) {
        Serial.println("ERROR: Invalid native call");
        runtime_error = true;
        running = false;
        return;
    }
    const auto& function = found->second;
    if (!checkMemory((instr.arg2 + 1) * sizeof(XenoValue) * 4 + 128))
        return;
    std::vector<XenoValue> args(instr.arg2);
    for (size_t i = args.size(); i > 0; --i) {
        if (!Pop(args[i - 1]))
            return;
        if (!xenoMatchesType(function.parameters[i - 1], args[i - 1].type)) {
            Serial.println("ERROR: Native function argument type mismatch");
            runtime_error = true;
            running = false;
            return;
        }
    }
    transient_bytes = (args.size() + 1) * sizeof(XenoValue) + 1024;
    native_roots = args;
    XenoNativeContext context{arrays,
                              security_config.getAllowedPins(),
                              string_table,
                              [this](const String& text) {
                                  XenoValue value = XenoValue::makeString(addString(text));
                                  native_roots.push_back(value);
                                  return value;
                              },
                              [this](size_t size) {
                                  XenoValue value = makeArray(size);
                                  native_roots.push_back(value);
                                  return value;
                              },
                              [this](uint32_t duration) { suspend(duration); },
                              [this](uint32_t duration, bool repeat, int32_t event) { return addTimer(duration, repeat, event); },
                              [this](int32_t id) { return cancelTimer(id); },
                              [this](int32_t event, const String& handler) { return bindEvent(event, handler); },
                              [this](int32_t event, int32_t value) { return event_queue && event_queue->post({event, value}); },
                              peripherals,
                              [this](size_t bytes) { return checkMemory(bytes); },
                              watch_gpio,
                              unwatch_gpio,
                              clock_ms,
                              buffers,
                              records,
                              [this](size_t size) {
                                  XenoValue value = makeBuffer(size);
                                  native_roots.push_back(value);
                                  return value;
                              },
                              [this]() {
                                  XenoValue value = makeRecord();
                                  native_roots.push_back(value);
                                  return value;
                              },
                              storage,
                              security_config.getMaxStringLength()};
    XenoValue result;
    String error;
    if (!function.invoke(context, args, result, error) || !xenoMatchesType(function.result_type, result.type)) {
        Serial.print("ERROR: ");
        Serial.println(error);
        runtime_error = true;
        running = false;
        return;
    }
    if ((result.type == TYPE_STRING && result.string_index >= string_table.size()) ||
        (result.type == TYPE_ARRAY && result.array_index >= arrays.size()) ||
        (result.type == TYPE_FLOAT && !std::isfinite(result.float_val)) ||
        (result.type == TYPE_DOUBLE && !std::isfinite(result.double_val)) ||
        (result.type == TYPE_BUFFER && result.object_index >= buffers.size()) ||
        (result.type == TYPE_OBJECT && result.object_index >= records.size())) {
        Serial.println("ERROR: Invalid native result");
        runtime_error = true;
        running = false;
        return;
    }
    native_roots.push_back(result);
    if (!runtime_error && checkMemory())
        Push(result);
    native_roots.clear();
    transient_bytes = 0;
}

void XenoVM::handleCALL(const XenoInstruction& instr) {
    if (instr.arg1 >= string_table.size()) {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: Invalid function name index in CALL");
        return;
    }
    String funcName = string_table[instr.arg1];

    auto it = function_table.find(funcName);
    if (it == function_table.end()) {
        runtime_error = true;
        running = false;
        Serial.print("ERROR: Function '");
        Serial.print(funcName);
        Serial.println("' not found in function table");
        running = false;
        return;
    }
    const FunctionInfo& funcInfo = it->second;

    if (stack_pointer - (call_stack.empty() ? 0 : call_stack.back().stack_base) < static_cast<uint32_t>(funcInfo.arity)) {
        runtime_error = true;
        running = false;
        Serial.print("ERROR: Not enough arguments on stack for function '");
        Serial.print(funcName);
        Serial.print("' (expected ");
        Serial.print(funcInfo.arity);
        Serial.print(", got ");
        Serial.print(stack_pointer);
        Serial.println(")");
        running = false;
        return;
    }

    if (call_stack.size() >= max_stack_size || funcInfo.address < 0 || static_cast<size_t>(funcInfo.address) >= program.size()) {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: Call depth limit or invalid function address");
        running = false;
        return;
    }
    uint32_t return_address = program_counter;  // уже указывает на следующую инструкцию

    if (!checkMemory((call_stack.capacity() + 2) * sizeof(CallFrame) + 512 + funcInfo.arity * 256))
        return;
    CallFrame frame;
    frame.return_address = return_address;
    frame.result_type = funcInfo.result_type;

    // Извлекаем аргументы
    std::vector<XenoValue> args(funcInfo.arity);
    for (int i = funcInfo.arity - 1; i >= 0; --i) {
        XenoValue val;
        if (!Pop(val)) {
            running = false;
            return;
        }
        XenoValue converted;
        String error;
        if (!xenoMatchesType(funcInfo.parameter_types[i], val.type) ||
            !xenoCast(val, funcInfo.parameter_types[i], converted, error)) {
            fail("Function argument type mismatch");
            return;
        }
        args[i] = converted;
    }

    frame.stack_base = stack_pointer;

    // Заполняем локальные переменные параметрами
    for (int i = 0; i < funcInfo.arity; ++i) {
        const String& paramName = funcInfo.parameters[i];
        frame.locals[paramName] = args[i];
    }

    call_stack.push_back(std::move(frame));
    program_counter = funcInfo.address;
}

// ---- ОБРАБОТЧИК OP_RETURN ----
void XenoVM::handleRETURN(const XenoInstruction& instr) {
    if (call_stack.empty()) {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: RETURN without active call frame");
        return;
    }

    // Извлекаем результат со стека (если есть)
    XenoValue result = XenoValue::makeInt(0);
    if (instr.arg1 != 0 && stack_pointer > call_stack.back().stack_base) {
        if (!Pop(result)) {
            running = false;
            return;
        }
    }

    XenoDataType expected = call_stack.back().result_type;
    if (expected == TYPE_VOID) {
        if (instr.arg1) {
            fail("void function returned a value");
            return;
        }
        result = XenoValue::makeNull();
    } else if (expected != TYPE_ANY) {
        XenoValue converted;
        String error;
        if (!instr.arg1 || !xenoMatchesType(expected, result.type) || !xenoCast(result, expected, converted, error)) {
            fail("Function return type mismatch or missing return");
            return;
        }
        result = converted;
    }
    // Восстанавливаем кадр
    CallFrame frame = std::move(call_stack.back());
    call_stack.pop_back();
    stack_pointer = frame.stack_base;

    // Восстанавливаем program_counter на адрес возврата
    program_counter = frame.return_address;

    if (frame.event_callback) {
        segment_instructions = frame.segment_before;
        return;
    }
    // Помещаем результат обратно на стек (для вызывающего кода)
    if (!Push(result)) {
        running = false;
        return;
    }

    // Локальные переменные уничтожаются автоматически при удалении frame
}

// ------------------------------------------------------------------
// Загрузка программы, выполнение, dumpState и др.
// ------------------------------------------------------------------

void XenoVM::setMaxInstructions(uint32_t max_instr) {
    if (max_instr < security_config.getMinInstructionsLimit()) {
        max_instructions = security_config.getMinInstructionsLimit();
        Serial.print("WARNING: max_instructions set to minimum: ");
        Serial.println(security_config.getMinInstructionsLimit());
    } else if (max_instr > security_config.getMaxInstructionsLimitValue()) {
        max_instructions = security_config.getMaxInstructionsLimitValue();
        Serial.print("WARNING: max_instructions set to maximum: ");
        Serial.println(security_config.getMaxInstructionsLimitValue());
    } else {
        max_instructions = max_instr;
    }
}

void XenoVM::loadProgram(const std::vector<XenoInstruction>& bytecode, const std::vector<String>& strings, bool less_output) {
    resetState();

    size_t load_estimate = sizeof(*this) + max_stack_size * sizeof(XenoValue) + bytecode.size() * sizeof(XenoInstruction) * 2 +
                           strings.size() * (sizeof(String) * 2 + 192);
    for (const auto& text : strings)
        load_estimate += text.length() * 4 + 64;
    if (load_estimate > memory_limit) {
        fail("Program exceeds VM memory budget");
        return;
    }
    std::vector<String> validated_strings;
    validated_strings.reserve(strings.size());
    for (const String& str : strings) {
        if (str.length() > security_config.getMaxStringLength()) {
            runtime_error = true;
            running = false;
            Serial.println("ERROR: String too long");
            return;
        }
        validated_strings.push_back(str);
    }

    if (!security.verifyBytecode(bytecode, validated_strings)) {
        runtime_error = true;
        running = false;
        Serial.println("SECURITY: Bytecode verification failed - refusing to load");
        return;
    }

    program = bytecode;
    string_table = validated_strings;
    static_strings = string_table.size();
    live_strings.assign(static_strings, true);
    program_strings.assign(static_strings, true);

    for (size_t i = 0; i < string_table.size(); ++i) {
        string_lookup[string_table[i]] = i;
    }

    running = true;
    if (!checkMemory())
        return;
    if (!less_output)
        Serial.println("\nProgram loaded and verified successfully");
}

bool XenoVM::step() {
    if (!running)
        return false;
    if (!checkMemory())
        return false;
    serviceTimers();
    if (sleeping) {
        if (static_cast<int32_t>(clock_ms() - wake_time) < 0)
            return true;
        sleeping = false;
    }
    if (waiting_input && !serviceInput())
        return running;
    if (call_stack.empty())
        dispatchEvent();
    if (main_finished && call_stack.empty()) {
        if (event_handlers.empty() && timers.empty())
            running = false;
        return running;
    }
    if ((instruction_count & 63) == 0)
        collectGarbage();
    if (program_counter >= program.size()) {
        Serial.println("ERROR: Program ended without HALT");
        runtime_error = true;
        running = false;
        return false;
    }

    ++iteration_count;

    const XenoInstruction& instr = program[program_counter++];

    if (++segment_instructions > max_instructions) {
        runtime_error = true;
        running = false;
        Serial.println("ERROR: Instruction limit exceeded - possible infinite loop");
        return false;
    }

    InstructionHandler handler = dispatch_table[instr.opcode];
    if (handler != nullptr) {
        (this->*handler)(instr);
    } else {
        runtime_error = true;
        running = false;
        Serial.print("ERROR: Unknown instruction ");
        Serial.println(instr.opcode);
        running = false;
        return false;
    }

    instruction_count++;

    return running;
}

void XenoVM::run(bool less_output) {
    if (!less_output)
        Serial.println("\nStarting Xeno VM...");
    Serial.println();

    while (running) {
        tick(256, 2000);
        if (running)
            delay(1);
    }
    Serial.println();
    if (!less_output)
        Serial.println("Xeno VM finished");
}

void XenoVM::stop() {
    running = false;
    program_counter = 0;
    stack_pointer = 0;
    call_stack.clear();
    variables.clear();
    native_roots.clear();
    transient_bytes = 0;
    timers.clear();
    event_handlers.clear();
    sleeping = waiting_input = main_finished = false;
    collectGarbage();
    std::vector<std::vector<XenoValue>>().swap(arrays);
    std::vector<bool>().swap(live_arrays);
    std::vector<std::vector<uint8_t>>().swap(buffers);
    std::vector<XenoRecord>().swap(records);
    std::vector<bool>().swap(live_buffers);
    std::vector<bool>().swap(live_records);
    std::vector<CallFrame>().swap(call_stack);
    std::vector<Timer>().swap(timers);
}

bool XenoVM::isRunning() const {
    return running;
}
uint32_t XenoVM::getPC() const {
    return program_counter;
}
uint32_t XenoVM::getSP() const {
    return stack_pointer;
}
uint32_t XenoVM::getInstructionCount() const {
    return instruction_count;
}
uint32_t XenoVM::getIterationCount() const {
    return iteration_count;
}

void XenoVM::dumpState() {
    Serial.println("\n=== VM State ===");

    Serial.print("Program Counter: ");
    Serial.println(program_counter);

    Serial.print("Stack Pointer: ");
    Serial.println(stack_pointer);

    Serial.print("Max Stack Size: ");
    Serial.println(max_stack_size);

    Serial.println("Stack: [");
    for (uint32_t i = 0; i < stack_pointer && i < 10; ++i) {
        String type_str;
        String value_str;
        switch (stack[i].type) {
            case TYPE_INT:
                type_str = "INT";
                value_str = String(stack[i].int_val);
                break;
            case TYPE_FLOAT:
                type_str = "FLOAT";
                value_str = String(stack[i].float_val, 4);
                break;
            case TYPE_STRING:
                type_str = "STRING";
                value_str = "\"" + string_table[stack[i].string_index] + "\"";
                break;
            case TYPE_BOOL:
                type_str = "BOOL";
                value_str = stack[i].bool_val ? "true" : "false";
                break;
            case TYPE_ARRAY:
                type_str = "ARRAY";
                value_str = "idx=" + String(stack[i].array_index) + " len=" + String(arrays[stack[i].array_index].size());
                break;
        }
        Serial.print("  ");
        Serial.print(i);
        Serial.print(": ");
        Serial.print(type_str);
        Serial.print(" ");
        Serial.println(value_str);
    }
    if (stack_pointer > 10)
        Serial.println("  ...");
    Serial.println("]");

    Serial.println("Global Variables: {");
    for (const auto& var : variables) {
        String type_str;
        String value_str;
        switch (var.second.type) {
            case TYPE_INT:
                type_str = "INT";
                value_str = String(var.second.int_val);
                break;
            case TYPE_FLOAT:
                type_str = "FLOAT";
                value_str = String(var.second.float_val, 4);
                break;
            case TYPE_STRING:
                type_str = "STRING";
                value_str = "\"" + string_table[var.second.string_index] + "\"";
                break;
            case TYPE_BOOL:
                type_str = "BOOL";
                value_str = var.second.bool_val ? "true" : "false";
                break;
            case TYPE_ARRAY:
                type_str = "ARRAY";
                value_str = "idx=" + String(var.second.array_index) + " len=" + String(arrays[var.second.array_index].size());
                break;
        }
        Serial.print("  ");
        Serial.print(var.first);
        Serial.print(": ");
        Serial.print(type_str);
        Serial.print(" ");
        Serial.println(value_str);
    }
    Serial.println("}");

    if (!call_stack.empty()) {
        Serial.println("Local variables (top frame): {");
        const CallFrame& frame = call_stack.back();
        for (const auto& var : frame.locals) {
            String type_str;
            String value_str;
            switch (var.second.type) {
                case TYPE_INT:
                    type_str = "INT";
                    value_str = String(var.second.int_val);
                    break;
                case TYPE_FLOAT:
                    type_str = "FLOAT";
                    value_str = String(var.second.float_val, 4);
                    break;
                case TYPE_STRING:
                    type_str = "STRING";
                    value_str = "\"" + string_table[var.second.string_index] + "\"";
                    break;
                case TYPE_BOOL:
                    type_str = "BOOL";
                    value_str = var.second.bool_val ? "true" : "false";
                    break;
                case TYPE_ARRAY:
                    type_str = "ARRAY";
                    value_str = "idx=" + String(var.second.array_index) + " len=" + String(arrays[var.second.array_index].size());
                    break;
            }
            Serial.print("  ");
            Serial.print(var.first);
            Serial.print(": ");
            Serial.print(type_str);
            Serial.print(" ");
            Serial.println(value_str);
        }
        Serial.println("}");
    }

    Serial.println();
}

void XenoVM::disassemble() {
    Debugger::disassemble(program, string_table, "Disassembly");
}
