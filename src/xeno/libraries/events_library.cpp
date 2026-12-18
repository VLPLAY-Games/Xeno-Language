// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0

#include <vector>

#include "xeno_library.h"
XenoLibrary xenoEventsLibrary() {
    XenoLibrary library;
    library.name = "events";
    XenoNativeFunction on;
    on.name = "on";
    on.parameters = {TYPE_INT, TYPE_STRING};
    on.result_type = TYPE_INT;
    on.invoke = [](XenoNativeContext& context, const std::vector<XenoValue>& args, XenoValue& result, String& error) {
        if (args[1].string_index >= context.strings.size() ||
            !context.on_event(args[0].int_val, context.strings[args[1].string_index])) {
            error = "Event handler must name a function with one parameter";
            return false;
        }
        result = XenoValue::makeInt(0);
        return true;
    };
    library.functions.push_back(on);
    XenoNativeFunction emit;
    emit.name = "emit";
    emit.parameters = {TYPE_INT, TYPE_INT};
    emit.result_type = TYPE_BOOL;
    emit.invoke = [](XenoNativeContext& context, const std::vector<XenoValue>& args, XenoValue& result, String&) {
        result = XenoValue::makeBool(context.post_event(args[0].int_val, args[1].int_val));
        return true;
    };
    library.functions.push_back(emit);
    XenoNativeFunction off;
    off.name = "off";
    off.parameters = {TYPE_INT};
    off.result_type = TYPE_BOOL;
    off.invoke = [](XenoNativeContext& context, const std::vector<XenoValue>& args, XenoValue& result, String&) {
        result = XenoValue::makeBool(context.on_event(args[0].int_val, ""));
        return true;
    };
    library.functions.push_back(off);
    XenoNativeFunction watch;
    watch.name = "watch";
    watch.parameters = {TYPE_INT, TYPE_INT, TYPE_INT};
    watch.result_type = TYPE_INT;
    watch.invoke = [](XenoNativeContext& context, const std::vector<XenoValue>& args, XenoValue& result, String& error) {
        if (!context.watch_gpio || !context.watch_gpio(args[0].int_val, args[1].int_val, args[2].int_val)) {
            error = "GPIO event binding rejected";
            return false;
        }
        result = XenoValue::makeInt(0);
        return true;
    };
    library.functions.push_back(watch);
    XenoNativeFunction unwatch;
    unwatch.name = "unwatch";
    unwatch.parameters = {TYPE_INT};
    unwatch.result_type = TYPE_BOOL;
    unwatch.invoke = [](XenoNativeContext& context, const std::vector<XenoValue>& args, XenoValue& result, String&) {
        result = XenoValue::makeBool(context.unwatch_gpio && context.unwatch_gpio(args[0].int_val));
        return true;
    };
    library.functions.push_back(unwatch);
    library.source =
        "set RISING " + String(RISING) + "\nset FALLING " + String(FALLING) + "\nset CHANGE " + String(CHANGE) + "\n";
    return library;
}
