#include <climits>
#include "xeno_library.h"

XenoLibrary xenoTimeLibrary() {
    XenoLibrary library;
    library.name = "time";
    XenoNativeFunction now;
    now.name = "millis";
    now.result_type = TYPE_INT;
    now.invoke = [](XenoNativeContext&, const std::vector<XenoValue>&, XenoValue& result, String&) {
        result = XenoValue::makeInt(static_cast<uint32_t>(millis()) & INT32_MAX);
        return true;
    };
    library.functions.push_back(now);
    XenoNativeFunction wait;
    wait.name = "sleep";
    wait.parameters = {TYPE_INT};
    wait.result_type = TYPE_INT;
    wait.invoke = [](XenoNativeContext&, const std::vector<XenoValue>& args, XenoValue& result, String& error) {
        if (args[0].int_val < 0 || args[0].int_val > 60000) { error = "Sleep must be 0..60000 ms"; return false; }
        delay(args[0].int_val);
        result = XenoValue::makeInt(0);
        return true;
    };
    library.functions.push_back(wait);
    return library;
}
