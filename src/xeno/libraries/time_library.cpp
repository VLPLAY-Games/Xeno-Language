// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0

#include <climits>
#include <vector>

#include "xeno_library.h"

XenoLibrary xenoTimeLibrary() {
    XenoLibrary library;
    library.name = "time";
    XenoNativeFunction now;
    now.name = "millis";
    now.result_type = TYPE_INT;
    now.invoke = [](XenoNativeContext& context, const std::vector<XenoValue>&, XenoValue& result, String&) {
        result = XenoValue::makeInt(context.milliseconds() & INT32_MAX);
        return true;
    };
    library.functions.push_back(now);
    XenoNativeFunction wait;
    wait.name = "sleep";
    wait.parameters = {TYPE_INT};
    wait.result_type = TYPE_INT;
    wait.invoke = [](XenoNativeContext& context, const std::vector<XenoValue>& args, XenoValue& result, String& error) {
        if (args[0].int_val < 0 || args[0].int_val > 60000) {
            error = "Sleep must be 0..60000 ms";
            return false;
        }
        context.sleep(args[0].int_val);
        result = XenoValue::makeInt(0);
        return true;
    };
    library.functions.push_back(wait);
    for (bool repeat : {false, true}) {
        XenoNativeFunction timer;
        timer.name = repeat ? "every" : "after";
        timer.parameters = {TYPE_INT, TYPE_INT};
        timer.result_type = TYPE_INT;
        timer.invoke = [repeat](XenoNativeContext& context, const std::vector<XenoValue>& args, XenoValue& result,
                                String& error) {
            if (args[0].int_val <= 0) {
                error = "Timer period must be positive";
                return false;
            }
            int32_t id = context.timer(args[0].int_val, repeat, args[1].int_val);
            if (!id) {
                error = "Timer capacity exceeded";
                return false;
            }
            result = XenoValue::makeInt(id);
            return true;
        };
        library.functions.push_back(timer);
    }
    XenoNativeFunction cancel;
    cancel.name = "cancel";
    cancel.parameters = {TYPE_INT};
    cancel.result_type = TYPE_BOOL;
    cancel.invoke = [](XenoNativeContext& context, const std::vector<XenoValue>& args, XenoValue& result, String&) {
        result = XenoValue::makeBool(context.cancel_timer(args[0].int_val));
        return true;
    };
    library.functions.push_back(cancel);
    return library;
}
