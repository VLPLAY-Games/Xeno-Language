// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0
#include <vector>

#include "../runtime/xeno_storage.h"
namespace {
struct Entry {
    const char* name;
    std::vector<XenoDataType> args;
    XenoDataType result;
};
XenoLibrary module(const char* name, const std::vector<Entry>& entries) {
    XenoLibrary lib;
    lib.name = name;
    for (const auto& entry : entries) {
        XenoNativeFunction f;
        f.name = String(name) + "." + entry.name;
        f.parameters = entry.args;
        f.result_type = entry.result;
        String op(entry.name);
        f.invoke = [name, op](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String& e) {
            if (!c.storage) {
                e = "No storage service";
                return false;
            }
            return c.storage->call(name, op, c, a, r, e);
        };
        lib.functions.push_back(f);
    }
    return lib;
}
}  // namespace
XenoLibrary xenoFilesLibrary() {
    return module("files", {{"open", {TYPE_STRING, TYPE_STRING}, TYPE_INT},
                            {"close", {TYPE_INT}, TYPE_NULL},
                            {"read", {TYPE_INT, TYPE_INT}, TYPE_BUFFER},
                            {"write", {TYPE_INT, TYPE_BUFFER}, TYPE_INT},
                            {"size", {TYPE_INT}, TYPE_UINT64},
                            {"position", {TYPE_INT}, TYPE_UINT64},
                            {"seek", {TYPE_INT, TYPE_UINT64}, TYPE_NULL},
                            {"flush", {TYPE_INT}, TYPE_NULL},
                            {"exists", {TYPE_STRING}, TYPE_BOOL},
                            {"remove", {TYPE_STRING}, TYPE_BOOL},
                            {"rename", {TYPE_STRING, TYPE_STRING}, TYPE_BOOL},
                            {"mkdir", {TYPE_STRING}, TYPE_BOOL},
                            {"rmdir", {TYPE_STRING}, TYPE_BOOL},
                            {"list", {TYPE_STRING}, TYPE_ARRAY}});
}
XenoLibrary xenoNVSLibrary() {
    return module("nvs", {{"set", {TYPE_STRING, TYPE_ANY}, TYPE_NULL},
                          {"get", {TYPE_STRING, TYPE_ANY}, TYPE_ANY},
                          {"has", {TYPE_STRING}, TYPE_BOOL},
                          {"remove", {TYPE_STRING}, TYPE_BOOL},
                          {"clear", {}, TYPE_NULL}});
}
XenoLibrary xenoPowerLibrary() {
    return module("power",
                  {{"light", {TYPE_UINT64}, TYPE_INT}, {"deep", {TYPE_UINT64}, TYPE_VOID}, {"wakeupCause", {}, TYPE_INT}});
}
