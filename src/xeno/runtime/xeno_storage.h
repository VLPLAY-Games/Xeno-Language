// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0
#ifndef SRC_XENO_RUNTIME_XENO_STORAGE_H_
#define SRC_XENO_RUNTIME_XENO_STORAGE_H_
#include <FS.h>

#include <memory>
#include <vector>

#include "../libraries/xeno_library.h"
class XenoStorage {
    struct Impl;
    std::unique_ptr<Impl> impl;

 public:
    XenoStorage();
    virtual ~XenoStorage();
    bool configureFiles(fs::FS* filesystem, const String& root, bool writable);
    bool configureNVS(const String& name, bool writable);
    void allowPower(bool allowed);
    virtual bool call(const String& module, const String& op, XenoNativeContext& context, const std::vector<XenoValue>& args,
                      XenoValue& result, String& error);
    void reset();
    size_t memoryUsage() const;
};
XenoLibrary xenoFilesLibrary();
XenoLibrary xenoNVSLibrary();
XenoLibrary xenoPowerLibrary();
#endif
