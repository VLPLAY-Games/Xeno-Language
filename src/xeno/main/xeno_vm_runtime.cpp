// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <limits>
#include <utility>
#include <vector>

#include "../runtime/xeno_peripherals.h"
#include "../runtime/xeno_storage.h"
#include "../runtime/xeno_types.h"
#include "xeno_vm.h"

void XenoVM::fail(const char* message) {
    Serial.print("ERROR: ");
    Serial.println(message);
    runtime_error = true;
    running = false;
}
void XenoVM::suspend(uint32_t duration) {
    if (duration > INT32_MAX) {
        fail("Sleep duration out of range");
        return;
    }
    wake_time = clock_ms() + duration;
    sleeping = duration != 0;
}
uint32_t XenoVM::tick(uint32_t instructions, uint32_t microseconds) {
    uint32_t start = clock_us(), before = instruction_count;
    if (!instructions || !microseconds)
        return 0;
    while (running && instruction_count - before < instructions) {
        uint32_t previous = instruction_count;
        step();
        if (previous == instruction_count || static_cast<uint32_t>(clock_us() - start) >= microseconds)
            break;
    }
    if (watchdog_hook && !runtime_error)
        watchdog_hook();
    return instruction_count - before;
}
int32_t XenoVM::addTimer(uint32_t duration, bool repeat, int32_t event) {
    if (!duration || duration > INT32_MAX || timers.size() >= 16 || !checkMemory(sizeof(Timer) * 32))
        return 0;
    // IDs are never reused during a run, including after cancellation.
    if (next_timer == INT32_MAX)
        return 0;
    int32_t id = next_timer++;
    timers.push_back({id, clock_ms() + duration, repeat ? duration : 0, event});
    return id;
}
bool XenoVM::cancelTimer(int32_t id) {
    for (auto it = timers.begin(); it != timers.end(); ++it) {
        if (it->id == id) {
            timers.erase(it);
            return true;
        }
    }
    return false;
}
void XenoVM::serviceTimers() {
    uint32_t now = clock_ms();
    for (auto it = timers.begin(); it != timers.end();) {
        if (static_cast<int32_t>(now - it->due) < 0) {
            ++it;
            continue;
        }
        if (event_queue)
            event_queue->post({it->event, it->id});
        if (it->period) {
            it->due += ((now - it->due) / it->period + 1) * it->period;
            ++it;
        } else
            it = timers.erase(it);
    }
}
bool XenoVM::bindEvent(int32_t event, const String& handler) {
    if (handler.isEmpty()) {
        event_handlers.erase(event);
        return true;
    }
    auto found = function_table.find(handler);
    if (found == function_table.end() || found->second.arity != 1 ||
        !xenoMatchesType(found->second.parameter_types[0], TYPE_INT) || !checkMemory(256 + handler.length() * 2))
        return false;
    event_handlers[event] = handler;
    return true;
}
bool XenoVM::dispatchEvent() {
    if (!event_queue)
        return false;
    XenoEvent event;
    // Bounded work even if another task is continuously posting unhandled events.
    for (unsigned i = 0; i < XenoEventQueue::CAPACITY && event_queue->receive(event); ++i) {
        auto handler = event_handlers.find(event.type);
        if (handler == event_handlers.end())
            continue;
        const auto& function = function_table.at(handler->second);
        if (!checkMemory(768))
            return false;
        CallFrame frame;
        frame.return_address = program_counter;
        frame.stack_base = stack_pointer;
        frame.event_callback = true;
        XenoValue converted;
        String error;
        if (!xenoCast(XenoValue::makeInt(event.value), function.parameter_types[0], converted, error)) {
            fail(error.c_str());
            return false;
        }
        frame.locals[function.parameters[0]] = converted;
        frame.result_type = function.result_type;
        frame.segment_before = segment_instructions;
        segment_instructions = 0;
        call_stack.push_back(std::move(frame));
        program_counter = function.address;
        return true;
    }
    return false;
}
bool XenoVM::serviceInput() {
    for (unsigned i = 0; i < 32 && Serial.available() > 0; ++i) {
        int ch = Serial.read();
        if (ch < 0)
            break;
        if (ch == '\r')
            continue;
        if (ch == '\n') {
            input_buffer.trim();
            XenoValue value;
            if (isBool(input_buffer))
                value = XenoValue::makeBool(input_buffer == "true");
            else if (isInteger(input_buffer))
                value = XenoValue::makeInt(input_buffer.toInt());
            else if (isFloat(input_buffer))
                value = XenoValue::makeFloat(input_buffer.toFloat());
            else
                value = XenoValue::makeString(addString(input_buffer));
            native_roots = {value};
            if (runtime_error || !checkMemory(256))
                return false;
            const String& name = string_table[input_variable];
            if (call_stack.empty())
                variables[name] = value;
            else
                call_stack.back().locals[name] = value;
            native_roots.clear();
            input_buffer = "";
            waiting_input = false;
            return true;
        }
        if (input_buffer.length() >= security_config.getMaxStringLength() || !checkMemory(64)) {
            fail("Input exceeds memory or string limit");
            return false;
        }
        input_buffer += static_cast<char>(ch);
    }
    if (static_cast<uint32_t>(clock_ms() - input_started) >= 30000)
        fail("Input timeout");
    return false;
}

// Conservative accounting for VM-owned storage, including STL node overhead and
// String spare capacity. Compiler/firmware and Arduino driver heaps are separate.
size_t XenoVM::memoryUsage() const {
    size_t bytes = buffers.capacity() * sizeof(std::vector<uint8_t>) + records.capacity() * sizeof(XenoRecord) +
                   (live_buffers.capacity() + live_records.capacity() + 7) / 8 + transient_bytes + sizeof(*this) +
                   max_stack_size * sizeof(XenoValue) + native_roots.capacity() * sizeof(XenoValue) +
                   program.capacity() * sizeof(XenoInstruction) + string_table.capacity() * sizeof(String) +
                   (event_queue ? sizeof(XenoEventQueue) : 0) + arrays.capacity() * sizeof(std::vector<XenoValue>) +
                   call_stack.capacity() * sizeof(CallFrame) + timers.capacity() * sizeof(Timer) +
                   (live_arrays.capacity() + live_strings.capacity() + program_strings.capacity() + 7) / 8 +
                   input_buffer.length() * 2 + 32;
    auto nameCost = [](const String& name) { return 128 + sizeof(XenoValue) + sizeof(String) + name.length() * 2; };
    for (const auto& text : string_table)
        bytes += 32 + text.length() * 2;
    for (const auto& entry : string_lookup)
        bytes += nameCost(entry.first);
    for (const auto& entry : variables)
        bytes += nameCost(entry.first);
    for (const auto& frame : call_stack)
        for (const auto& entry : frame.locals)
            bytes += nameCost(entry.first);
    for (const auto& array : arrays)
        bytes += array.capacity() * sizeof(XenoValue);
    for (const auto& buffer : buffers)
        bytes += buffer.capacity();
    for (const auto& record : records) {
        bytes += record.name.length() * 2;
        for (const auto& field : record.fields)
            bytes += nameCost(field.first);
        for (const auto& field : record.constraints)
            bytes += nameCost(field.first);
    }
    for (const auto& entry : event_handlers)
        bytes += nameCost(entry.second);
    for (const auto& entry : function_table) {
        bytes += nameCost(entry.first) + entry.second.parameters.capacity() * sizeof(String) +
                 entry.second.parameter_types.capacity() * sizeof(XenoDataType);
        for (const auto& name : entry.second.parameters)
            bytes += 32 + name.length() * 2;
    }
    for (const auto& entry : native_functions)
        bytes +=
            nameCost(entry.first) + sizeof(XenoNativeFunction) + entry.second.parameters.capacity() * sizeof(XenoDataType) + 128;
    if (peripherals)
        bytes += peripherals->memoryUsage();
    if (storage)
        bytes += storage->memoryUsage();
    return bytes;
}
bool XenoVM::checkMemory(size_t extra) {
    size_t used = memoryUsage();
    if (used > memory_peak)
        memory_peak = used;
    if (used > memory_limit || extra > memory_limit - used) {
        collectGarbage();
        used = memoryUsage();
        if (used > memory_limit || extra > memory_limit - used) {
            fail("VM memory budget exceeded");
            return false;
        }
    }
    return true;
}
XenoValue XenoVM::makeArray(size_t size) {
    if (size > 1024 || !checkMemory(size * sizeof(XenoValue) + sizeof(std::vector<XenoValue>) * (arrays.capacity() + 2) + 128)) {
        if (!runtime_error)
            fail("Invalid array size");
        return XenoValue();
    }
    for (size_t i = 0; i < arrays.size(); ++i) {
        if (!live_arrays[i]) {
            arrays[i].assign(size, XenoValue::makeInt(0));
            live_arrays[i] = true;
            return XenoValue::makeArray(i);
        }
    }
    if (arrays.size() >= 65535) {
        fail("Too many arrays");
        return XenoValue();
    }
    arrays.emplace_back(size, XenoValue::makeInt(0));
    live_arrays.push_back(true);
    return XenoValue::makeArray(arrays.size() - 1);
}
size_t XenoVM::collectGarbage() {
    size_t before = memoryUsage();
    std::vector<bool> marked_arrays(arrays.size(), false), marked_strings(string_table.size(), false);
    std::vector<bool> marked_buffers(buffers.size(), false), marked_records(records.size(), false);
    std::vector<XenoValue> pending;
    auto mark = [&](const XenoValue& value) {
        if (value.type == TYPE_STRING && value.string_index < marked_strings.size())
            marked_strings[value.string_index] = true;
        if (value.type == TYPE_ARRAY && value.array_index < marked_arrays.size() && !marked_arrays[value.array_index]) {
            marked_arrays[value.array_index] = true;
            pending.push_back(value);
        }
        if (value.type == TYPE_BUFFER && value.object_index < marked_buffers.size())
            marked_buffers[value.object_index] = true;
        if (value.type == TYPE_OBJECT && value.object_index < marked_records.size() && !marked_records[value.object_index]) {
            marked_records[value.object_index] = true;
            pending.push_back(value);
        }
    };
    for (const auto& value : native_roots)
        mark(value);
    for (uint32_t i = 0; i < stack_pointer; ++i)
        mark(stack[i]);
    for (const auto& entry : variables)
        mark(entry.second);
    for (const auto& frame : call_stack)
        for (const auto& entry : frame.locals)
            mark(entry.second);
    while (!pending.empty()) {
        XenoValue parent = pending.back();
        pending.pop_back();
        if (parent.type == TYPE_ARRAY)
            for (const auto& value : arrays[parent.array_index])
                mark(value);
        else
            for (const auto& field : records[parent.object_index].fields)
                mark(field.second);
    }
    for (size_t i = 0; i < arrays.size(); ++i)
        if (!marked_arrays[i]) {
            std::vector<XenoValue>().swap(arrays[i]);
            live_arrays[i] = false;
        }
    for (size_t i = 0; i < string_table.size(); ++i)
        if (!program_strings[i] && !marked_strings[i]) {
            auto found = string_lookup.find(string_table[i]);
            if (found != string_lookup.end() && found->second == i)
                string_lookup.erase(found);
            string_table[i] = String();
            live_strings[i] = false;
        }
    for (size_t i = 0; i < buffers.size(); ++i)
        if (!marked_buffers[i]) {
            std::vector<uint8_t>().swap(buffers[i]);
            live_buffers[i] = false;
        }
    for (size_t i = 0; i < records.size(); ++i)
        if (!marked_records[i]) {
            records[i] = XenoRecord();
            live_records[i] = false;
        }
    size_t after = memoryUsage();
    return before > after ? before - after : 0;
}
