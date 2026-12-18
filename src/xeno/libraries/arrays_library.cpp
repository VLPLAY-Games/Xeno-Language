// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0

#include <vector>

#include "xeno_library.h"

XenoLibrary xenoArraysLibrary() {
    XenoLibrary library;
    library.name = "arrays";
    XenoNativeFunction length;
    length.name = "len";
    length.parameters = {TYPE_ARRAY};
    length.result_type = TYPE_INT;
    length.invoke = [](XenoNativeContext& context, const std::vector<XenoValue>& args, XenoValue& result, String& error) {
        if (args[0].array_index >= context.arrays.size()) {
            error = "Invalid array";
            return false;
        }
        result = XenoValue::makeInt(context.arrays[args[0].array_index].size());
        return true;
    };
    library.functions.push_back(length);
    XenoNativeFunction get;
    get.name = "get";
    get.parameters = {TYPE_ARRAY, TYPE_INT};
    get.result_type = TYPE_ANY;
    get.invoke = [](XenoNativeContext& context, const std::vector<XenoValue>& args, XenoValue& result, String& error) {
        if (args[0].array_index >= context.arrays.size()) {
            error = "Invalid array";
            return false;
        }
        const auto& array = context.arrays[args[0].array_index];
        int32_t index = args[1].int_val;
        if (index < 0 || static_cast<size_t>(index) >= array.size()) {
            error = "Array index out of bounds";
            return false;
        }
        result = array[index];
        return true;
    };
    library.functions.push_back(get);
    return library;
}
