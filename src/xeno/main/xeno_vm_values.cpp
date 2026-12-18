// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0
#include <utility>
#include <vector>

#include "../runtime/xeno_types.h"
#include "xeno_vm.h"

XenoValue XenoVM::makeBuffer(size_t size) {
    if (size > 65536 || !checkMemory(size + (buffers.capacity() + 2) * sizeof(std::vector<uint8_t>) + 128)) {
        if (!runtime_error)
            fail("Invalid buffer size");
        return XenoValue::makeNull();
    }
    for (size_t i = 0; i < buffers.size(); ++i)
        if (!live_buffers[i]) {
            buffers[i].assign(size, 0);
            live_buffers[i] = true;
            return XenoValue::makeObject(TYPE_BUFFER, i);
        }
    if (buffers.size() >= 65535) {
        fail("Too many buffers");
        return XenoValue::makeNull();
    }
    buffers.emplace_back(size, 0);
    live_buffers.push_back(true);
    return XenoValue::makeObject(TYPE_BUFFER, buffers.size() - 1);
}
XenoValue XenoVM::makeRecord() {
    if (!checkMemory((records.capacity() + 2) * sizeof(XenoRecord) + 512))
        return XenoValue::makeNull();
    for (size_t i = 0; i < records.size(); ++i)
        if (!live_records[i]) {
            records[i] = XenoRecord();
            live_records[i] = true;
            return XenoValue::makeObject(TYPE_OBJECT, i);
        }
    if (records.size() >= 65535) {
        fail("Too many records");
        return XenoValue::makeNull();
    }
    records.emplace_back();
    live_records.push_back(true);
    return XenoValue::makeObject(TYPE_OBJECT, records.size() - 1);
}
void XenoVM::handleVALUE(const XenoInstruction& instr) {
    if (instr.opcode == OP_CAST) {
        XenoValue value, converted;
        String error;
        if (!Pop(value))
            return;
        if (!xenoCast(value, static_cast<XenoDataType>(instr.arg1), converted, error))
            fail(error.c_str());
        else
            Push(converted);
        return;
    }
    if (instr.arg2 == TYPE_NULL) {
        Push(XenoValue::makeNull());
        return;
    }
    if (instr.arg1 >= string_table.size()) {
        fail("Invalid numeric literal");
        return;
    }
    XenoValue value;
    if (!xenoParseNumber(string_table[instr.arg1], value) || value.type != instr.arg2) {
        fail("Invalid numeric literal");
        return;
    }
    Push(value);
}
void XenoVM::handleFIELD(const XenoInstruction& instr) {
    if (instr.arg1 >= string_table.size()) {
        fail("Invalid record key");
        return;
    }
    String key = string_table[instr.arg1];
    // Admission may collect, so keep both operands rooted until it completes.
    if (instr.opcode == OP_FIELD_SET && !checkMemory(512 + key.length() * 4))
        return;
    XenoValue value, object;
    if (instr.opcode == OP_FIELD_SET && !Pop(value))
        return;
    if (!Pop(object))
        return;
    if (object.type != TYPE_OBJECT || object.object_index >= records.size() || !live_records[object.object_index]) {
        fail("Field access requires a record");
        return;
    }
    auto& record = records[object.object_index];
    if (instr.opcode == OP_FIELD_GET) {
        auto found = record.fields.find(key);
        if (found == record.fields.end()) {
            fail("Record field not found");
            return;
        }
        Push(found->second);
        return;
    }
    if ((record.sealed && record.constraints.find(key) == record.constraints.end()) ||
        (record.fields.size() >= 128 && !record.fields.count(key))) {
        fail("Unknown typed field or record capacity exceeded");
        return;
    }
    auto type = record.constraints.find(key);
    if (type != record.constraints.end() && value.type != TYPE_NULL) {
        XenoValue converted;
        String error;
        if (!xenoMatchesType(type->second, value.type) || !xenoCast(value, type->second, converted, error)) {
            fail("Record field type mismatch");
            return;
        }
        value = converted;
    }
    record.fields[key] = value;
}

bool XenoVM::loadFragment(const std::vector<XenoInstruction>& code, const std::vector<String>& strings, size_t entry) {
    if (running || entry >= code.size())
        return false;
    runtime_error = false;
    call_stack.clear();
    native_roots.clear();
    sleeping = waiting_input = main_finished = false;
    if (!checkMemory(code.size() * sizeof(XenoInstruction) * 2 + strings.size() * 256))
        return false;
    struct RootMask {
        std::vector<bool>& current;
        const std::vector<bool>& live;
        std::vector<bool> saved;
        bool committed = false;
        RootMask(std::vector<bool>& mask, const std::vector<bool>& values) : current(mask), live(values), saved(mask) {}
        ~RootMask() {
            if (!committed) {
                current = saved;
                current.resize(live.size(), false);
            }
        }
    } roots(program_strings, live_strings);
    std::vector<XenoInstruction> mapped = code;
    std::vector<uint32_t> indices;
    for (const auto& text : strings) {
        uint32_t index = addString(text);
        if (runtime_error)
            return false;
        indices.push_back(index);
        program_strings[index] = true;
    }
    auto usesString = [](uint8_t op) {
        return op == OP_PRINT || op == OP_STORE || op == OP_LOAD || op == OP_PUSH_STRING || op == OP_INPUT || op == OP_CALL ||
               op == OP_NATIVE_CALL || op == OP_PUSH_VALUE || op == OP_FIELD_GET || op == OP_FIELD_SET;
    };
    for (auto& instruction : mapped)
        if (usesString(instruction.opcode))
            instruction.arg1 = indices[instruction.arg1];
    if (!security.verifyBytecode(mapped, string_table))
        return false;
    if (!checkMemory(mapped.capacity() * sizeof(XenoInstruction)))
        return false;
    program = std::move(mapped);
    program_counter = entry;
    std::fill(program_strings.begin(), program_strings.end(), false);
    for (const auto& instruction : program)
        if (usesString(instruction.opcode))
            program_strings[instruction.arg1] = true;
    instruction_count = iteration_count = segment_instructions = 0;
    max_instructions = security_config.getCurrentMaxInstructions();
    running = true;
    roots.committed = true;
    return true;
}
