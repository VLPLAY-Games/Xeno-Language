// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0
#ifndef SRC_XENOREPL_H_
#define SRC_XENOREPL_H_
#include "XenoLanguage.h"
// Single-owner, nonblocking Serial REPL. Call poll() from the task owning the VM.
class XenoRepl {
    XenoLanguage& language;
    String line, chunk;
    int nesting = 0;
    bool active = false, prompt_pending = true;
    void submit();

 public:
    explicit XenoRepl(XenoLanguage& runtime) : language(runtime) {}
    void begin();
    void poll();
    bool isActive() const {
        return active;
    }
};
#endif
