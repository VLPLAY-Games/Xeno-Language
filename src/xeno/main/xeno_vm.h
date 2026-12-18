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

#ifndef SRC_XENO_MAIN_XENO_VM_H_
#define SRC_XENO_MAIN_XENO_VM_H_

#include <map>
#include <stack>
#include <vector>

#include "../libraries/xeno_library.h"
#include "../runtime/xeno_events.h"
#include "../security/xeno_security.h"
#include "../security/xeno_security_config.h"
#include "../xeno_common.h"

class XenoVM {
 private:
    std::vector<XenoInstruction> program;
    std::vector<String> string_table;
    std::map<String, uint16_t> string_lookup;
    uint32_t program_counter;

    XenoValue* stack;
    uint32_t stack_pointer;
    const uint32_t max_stack_size;

    std::map<String, XenoValue> variables;  // Глобальные переменные
    std::vector<std::vector<XenoValue>> arrays;
    std::vector<std::vector<uint8_t>> buffers;
    std::vector<XenoRecord> records;
    std::vector<bool> live_buffers, live_records;
    XenoValue makeBuffer(size_t size);
    XenoValue makeRecord();
    bool loadFragment(const std::vector<XenoInstruction>& code, const std::vector<String>& strings, size_t entry);
    void handleVALUE(const XenoInstruction& instr);
    void handleFIELD(const XenoInstruction& instr);
    bool running;
    bool runtime_error;
    bool main_finished = false;
    bool sleeping = false;
    uint32_t wake_time = 0;
    bool waiting_input = false;
    uint32_t input_started = 0;
    uint32_t input_variable = 0;
    String input_buffer;
    XenoPeripherals* peripherals = nullptr;
    XenoStorage* storage = nullptr;
    size_t memory_limit = 128 * 1024;
    size_t memory_peak = 0;
    size_t transient_bytes = 0;
    size_t static_strings = 0;
    std::vector<bool> program_strings;
    std::vector<bool> live_arrays;
    std::vector<bool> live_strings;
    struct Timer {
        int32_t id;
        uint32_t due;
        uint32_t period;
        int32_t event;
    };
    std::vector<Timer> timers;
    int32_t next_timer = 1;
    std::map<int32_t, String> event_handlers;
    XenoEventQueue* event_queue = nullptr;
    std::function<bool(int, int32_t, int)> watch_gpio;
    std::function<bool(int)> unwatch_gpio;
    std::function<void()> watchdog_hook;
    std::function<uint32_t()> clock_ms = []() { return static_cast<uint32_t>(millis()); };
    std::function<uint32_t()> clock_us = []() { return static_cast<uint32_t>(micros()); };
    bool truthy(const XenoValue& value) const;
    void fail(const char* message);
    void suspend(uint32_t milliseconds);
    void serviceTimers();
    bool dispatchEvent();
    bool serviceInput();
    bool checkMemory(size_t extra = 0);
    size_t memoryUsage() const;
    size_t collectGarbage();
    XenoValue makeArray(size_t size);
    uint32_t tick(uint32_t instructions, uint32_t microseconds);
    int32_t addTimer(uint32_t delay, bool repeat, int32_t event);
    bool cancelTimer(int32_t id);
    bool bindEvent(int32_t event, const String& handler);
    std::map<String, XenoNativeFunction> native_functions;
    uint32_t instruction_count;
    uint32_t segment_instructions = 0;
    std::vector<XenoValue> native_roots;
    uint32_t max_instructions;
    uint32_t iteration_count;
    static const uint32_t MAX_ITERATIONS = 100000;
    XenoSecurity security;
    XenoSecurityConfig& security_config;

    // Стек вызовов
    std::vector<CallFrame> call_stack;

    // Таблица функций
    std::map<String, FunctionInfo> function_table;

    friend class XenoLanguage;

    typedef void (XenoVM::*InstructionHandler)(const XenoInstruction&);
    InstructionHandler dispatch_table[256];

    void initializeDispatchTable();
    void resetState();
    String convertToString(const XenoValue& val);
    float toFloat(const XenoValue& v);
    bool Push(const XenoValue& value);
    bool Pop(XenoValue& value);
    bool PopTwo(XenoValue& a, XenoValue& b);
    bool Peek(XenoValue& value);
    bool Add(int32_t a, int32_t b, int32_t& result);
    bool Sub(int32_t a, int32_t b, int32_t& result);
    bool Mul(int32_t a, int32_t b, int32_t& result);
    bool Pow(int32_t base, int32_t exponent, int32_t& result);
    bool Mod(int32_t a, int32_t b, int32_t& result);
    XenoValue convertToFloat(const XenoValue& val);
    bool bothNumeric(const XenoValue& a, const XenoValue& b);
    XenoValue performAddition(const XenoValue& a, const XenoValue& b);
    XenoValue performSubtraction(const XenoValue& a, const XenoValue& b);
    XenoValue performMultiplication(const XenoValue& a, const XenoValue& b);
    XenoValue performDivision(const XenoValue& a, const XenoValue& b);
    XenoValue performModulo(const XenoValue& a, const XenoValue& b);
    XenoValue performPower(const XenoValue& a, const XenoValue& b);
    bool performComparison(const XenoValue& a, const XenoValue& b, uint8_t op);
    uint16_t addString(const String& str);
    bool isInteger(const String& str);
    bool isFloat(const String& str);
    bool isBool(const String& str);

    void handleNOP(const XenoInstruction& instr);
    void handlePRINT(const XenoInstruction& instr);
    void handleLED_ON(const XenoInstruction& instr);
    void handleLED_OFF(const XenoInstruction& instr);
    void handleDELAY(const XenoInstruction& instr);
    void handlePUSH(const XenoInstruction& instr);
    void handlePUSH_FLOAT(const XenoInstruction& instr);
    void handlePUSH_BOOL(const XenoInstruction& instr);
    void handlePUSH_STRING(const XenoInstruction& instr);
    void handlePOP(const XenoInstruction& instr);
    void handleINPUT(const XenoInstruction& instr);
    void handleEQ(const XenoInstruction& instr);
    void handleNEQ(const XenoInstruction& instr);
    void handleLT(const XenoInstruction& instr);
    void handleGT(const XenoInstruction& instr);
    void handleLTE(const XenoInstruction& instr);
    void handleGTE(const XenoInstruction& instr);
    void handlePRINT_NUM(const XenoInstruction& instr);
    void handleSTORE(const XenoInstruction& instr);
    void handleLOAD(const XenoInstruction& instr);
    void handleJUMP(const XenoInstruction& instr);
    void handleJUMP_IF(const XenoInstruction& instr);
    void handleHALT(const XenoInstruction& instr);
    void handleBINARY_OP(const XenoInstruction& instr);
    void handleComparisonOp(const XenoInstruction& instr, uint8_t op);
    void handlePushOp(const XenoInstruction& instr, XenoDataType type);

    // Новые обработчики
    void handleSHORT_CIRCUIT(const XenoInstruction& instr);
    void handleAND(const XenoInstruction& instr);
    void handleOR(const XenoInstruction& instr);
    void handleNOT(const XenoInstruction& instr);
    void handleNEG(const XenoInstruction& instr);
    void handleARRAY_NEW(const XenoInstruction& instr);
    void handleARRAY_GET(const XenoInstruction& instr);
    void handleARRAY_SET(const XenoInstruction& instr);
    void handleARRAY_LEN(const XenoInstruction& instr);
    void handleANALOG_READ(const XenoInstruction& instr);
    void handleANALOG_WRITE(const XenoInstruction& instr);
    void handleDIGITAL_READ(const XenoInstruction& instr);
    void handleCONVERT_TO_FLOAT(const XenoInstruction& instr);

    // Обработчики функций
    void handleCALL(const XenoInstruction& instr);
    void handleNATIVE_CALL(const XenoInstruction& instr);
    void handleRETURN(const XenoInstruction& instr);  // добавлен

 protected:
    explicit XenoVM(XenoSecurityConfig& config);
    ~XenoVM();
    void setMaxInstructions(uint32_t max_instr);
    void loadProgram(const std::vector<XenoInstruction>& bytecode, const std::vector<String>& strings, bool less_output = true);
    void setFunctionTable(const std::map<String, FunctionInfo>& functions);
    bool step();
    void run(bool less_output = true);
    void stop();
    bool isRunning() const;
    uint32_t getPC() const;
    uint32_t getSP() const;
    uint32_t getInstructionCount() const;
    uint32_t getIterationCount() const;
    void dumpState();
    void disassemble();
};

#endif  // SRC_XENO_XENO_VM_H_
