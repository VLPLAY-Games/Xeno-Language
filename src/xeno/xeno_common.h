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

#ifndef SRC_XENO_XENO_COMMON_H_
#define SRC_XENO_XENO_COMMON_H_

#include <Arduino.h>

#include <map>
#include <vector>

// Operation codes for Xeno bytecode
enum XenoOpcodes {
    OP_NOP = 0,
    OP_PRINT = 1,
    OP_LED_ON = 2,
    OP_LED_OFF = 3,
    OP_DELAY = 4,
    OP_PUSH = 5,
    OP_POP = 6,
    OP_ADD = 7,
    OP_SUB = 8,
    OP_MUL = 9,
    OP_DIV = 10,
    OP_JUMP = 11,
    OP_JUMP_IF = 12,
    OP_PRINT_NUM = 13,
    OP_STORE = 14,
    OP_LOAD = 15,
    OP_MOD = 16,
    OP_ABS = 17,
    OP_POW = 18,
    OP_EQ = 19,
    OP_NEQ = 20,
    OP_LT = 21,
    OP_GT = 22,
    OP_LTE = 23,
    OP_GTE = 24,
    OP_PUSH_FLOAT = 25,
    OP_PUSH_STRING = 26,
    OP_MAX = 27,
    OP_MIN = 28,
    OP_SQRT = 29,
    OP_INPUT = 30,
    OP_PUSH_BOOL = 31,
    OP_SIN = 32,
    OP_COS = 33,
    OP_TAN = 34,

    // Новые опкоды
    OP_AND = 35,
    OP_OR = 36,
    OP_NOT = 37,
    OP_NEG = 38,
    OP_ARRAY_NEW = 39,
    OP_ARRAY_GET = 40,
    OP_ARRAY_SET = 41,
    OP_ARRAY_LEN = 42,
    OP_ANALOG_READ = 43,
    OP_ANALOG_WRITE = 44,
    OP_DIGITAL_READ = 45,
    OP_CONVERT_TO_FLOAT = 46,

    // Опкоды для функций
    OP_FUNC_START = 47,
    OP_FUNC_END = 48,
    OP_CALL = 49,
    OP_RETURN = 50,
    OP_NATIVE_CALL = 51,
    OP_SC_AND = 52,
    OP_SC_OR = 53,
    OP_TO_BOOL = 54,
    OP_PUSH_VALUE = 55,
    OP_CAST = 56,
    OP_FIELD_GET = 57,
    OP_FIELD_SET = 58,

    OP_HALT = 255
};

// Data types
enum XenoDataType {
    TYPE_INT = 0,
    TYPE_FLOAT = 1,
    TYPE_STRING = 2,
    TYPE_BOOL = 3,
    TYPE_ARRAY = 4,
    TYPE_ANY = 5,
    TYPE_NULL = 6,
    TYPE_INT64 = 7,
    TYPE_UINT64 = 8,
    TYPE_DOUBLE = 9,
    TYPE_BUFFER = 10,
    TYPE_OBJECT = 11,
    TYPE_VOID = 12
};

// Value structure
struct XenoValue {
    XenoDataType type;
    union {
        int32_t int_val;
        float float_val;
        uint16_t string_index;
        bool bool_val;
        uint16_t array_index;
        int64_t int64_val;
        uint64_t uint64_val;
        double double_val;
        uint16_t object_index;
    };

    XenoValue();

    static XenoValue makeInt(int32_t val);
    static XenoValue makeFloat(float val);
    static XenoValue makeString(uint16_t str_idx);
    static XenoValue makeBool(bool val);
    static XenoValue makeArray(uint16_t arr_idx);
    static XenoValue makeNull();
    static XenoValue makeInt64(int64_t value);
    static XenoValue makeUInt64(uint64_t value);
    static XenoValue makeDouble(double value);
    static XenoValue makeObject(XenoDataType type, uint16_t index);
};

struct XenoRecord {
    String name;
    bool sealed = false;
    std::map<String, XenoValue> fields;
    std::map<String, XenoDataType> constraints;
};

// Bytecode instruction
struct XenoInstruction {
    uint8_t opcode;
    uint32_t arg1;
    uint16_t arg2;

    explicit XenoInstruction(uint8_t op = OP_NOP, uint32_t a1 = 0, uint16_t a2 = 0);
};

// Loop info
struct LoopInfo {
    String var_name;
    int start_address;
    int condition_address;
    int end_jump_address;
};

// If context
struct IfContext {
    std::vector<int> if_jumps;
    std::vector<int> else_jumps;
};

// Function info (for compiler)
struct FunctionInfo {
    String name;
    std::vector<String> parameters;
    int address;
    int arity;
    std::vector<XenoDataType> parameter_types;
    XenoDataType result_type = TYPE_ANY;
};

// CallFrame for VM
struct CallFrame {
    uint32_t return_address;
    uint32_t stack_base;
    bool event_callback = false;
    uint32_t segment_before = 0;
    XenoDataType result_type = TYPE_ANY;
    std::map<String, XenoValue> locals;
};

// Constants for import limits (used in XenoSecurityConfig)
#define XENO_MAX_IMPORT_DEPTH_DEFAULT 8
#define XENO_MAX_IMPORT_COUNT_DEFAULT 64

#endif  // SRC_XENO_XENO_COMMON_H_
