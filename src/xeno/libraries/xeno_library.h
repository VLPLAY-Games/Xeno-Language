// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0

#ifndef SRC_XENO_LIBRARIES_XENO_LIBRARY_H_
#define SRC_XENO_LIBRARIES_XENO_LIBRARY_H_

#include <functional>
#include <vector>

#include "../xeno_common.h"

// Native extensions receive values, never VM stack or instruction pointers.
class XenoPeripherals;
class XenoStorage;
struct XenoNativeContext {
    std::vector<std::vector<XenoValue>>& arrays;
    const std::vector<uint8_t>& allowed_pins;
    const std::vector<String>& strings;
    std::function<XenoValue(const String&)> make_string;
    std::function<XenoValue(size_t)> make_array;
    std::function<void(uint32_t)> sleep;
    std::function<int32_t(uint32_t, bool, int32_t)> timer;
    std::function<bool(int32_t)> cancel_timer;
    std::function<bool(int32_t, const String&)> on_event;
    std::function<bool(int32_t, int32_t)> post_event;
    XenoPeripherals* peripherals;
    std::function<bool(size_t)> reserve_memory;
    std::function<bool(int, int32_t, int)> watch_gpio;
    std::function<bool(int)> unwatch_gpio;
    std::function<uint32_t()> milliseconds;
    std::vector<std::vector<uint8_t>>& buffers;
    std::vector<XenoRecord>& records;
    std::function<XenoValue(size_t)> make_buffer;
    std::function<XenoValue()> make_record;
    XenoStorage* storage;
    size_t max_string_length;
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
XenoLibrary xenoEventsLibrary();
XenoLibrary xenoTypesLibrary();
XenoLibrary xenoBytesLibrary();
XenoLibrary xenoRecordsLibrary();
XenoLibrary xenoStringsLibrary();
bool xenoMatchesType(XenoDataType expected, XenoDataType actual);

#endif  // SRC_XENO_LIBRARIES_XENO_LIBRARY_H_
