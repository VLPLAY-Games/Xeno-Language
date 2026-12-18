// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0
#include "XenoRepl.h"
void XenoRepl::begin() {
    active = true;
    prompt_pending = true;
    nesting = 0;
    line = chunk = "";
    Serial.println("Xeno REPL: .help .globals .gc .reset .quit; Ctrl-C cancels execution");
}
void XenoRepl::submit() {
    line.trim();
    if (!nesting && line == ".quit") {
        language.stop();
        active = false;
        return;
    }
    if (!nesting && line == ".reset") {
        language.resetSession();
        prompt_pending = true;
        return;
    }
    if (!nesting && line == ".help") {
        Serial.println("Statements or expressions; multiline func/if/for/while/namespace blocks. .globals .gc .reset .quit");
        prompt_pending = true;
        return;
    }
    if (!nesting && line == ".globals") {
        for (const auto& value : language.getGlobals()) {
            Serial.print(value.first);
            Serial.print(" = ");
            Serial.println(value.second);
        }
        prompt_pending = true;
        return;
    }
    if (!nesting && line == ".gc") {
        Serial.println(language.collectGarbage());
        prompt_pending = true;
        return;
    }
    if (line.isEmpty() && !nesting) {
        prompt_pending = true;
        return;
    }
    int space = line.indexOf(' ');
    String first = space < 0 ? line : line.substring(0, space);
    bool opens = first == "func" || first == "if" || first == "for" || first == "while" || first == "namespace";
    bool closes = first == "endfunc" || first == "endif" || first == "endfor" || first == "endwhile" || first == "endnamespace";
    if (!nesting && !opens && first != "set" && first != "import" && first != "array" && first != "print" && first != "input" &&
        first != "halt" && first != "delay" && !line.startsWith("//") && first != "push" && first != "pop" &&
        first != "printnum") {
        if (line.startsWith("= "))
            line = line.substring(2);
        line = "print = " + line;
    }
    chunk += line + "\n";
    nesting += opens ? 1 : closes ? -1 : 0;
    if (nesting > 0) {
        prompt_pending = true;
        return;
    }
    if (nesting < 0 || !language.startEvaluation(chunk))
        Serial.println("REPL evaluation failed");
    nesting = 0;
    chunk = "";
    prompt_pending = true;
}
void XenoRepl::poll() {
    if (!active)
        return;
    if (Serial.available() && Serial.peek() == 3) {
        Serial.read();
        language.resetSession();
        nesting = 0;
        line = chunk = "";
        prompt_pending = true;
        Serial.println("Cancelled; session reset");
        return;
    }
    if (language.isRunning())
        language.tick(Serial.available() ? 1 : 128, 1000);
    if (!language.isSessionIdle())
        return;
    if (prompt_pending) {
        Serial.print(nesting ? "... " : ">>> ");
        prompt_pending = false;
    }
    for (unsigned i = 0; i < 32 && Serial.available(); ++i) {
        int ch = Serial.read();
        if (ch < 0)
            break;
        if (ch == '\r')
            continue;
        if (ch == '\n') {
            submit();
            line = "";
            break;
        }
        if (ch == 8 || ch == 127) {
            if (!line.isEmpty())
                line = line.substring(0, line.length() - 1);
            continue;
        }
        if (line.length() >= 512 || chunk.length() + line.length() >= 65536) {
            Serial.println("REPL input limit exceeded; block discarded");
            line = chunk = "";
            nesting = 0;
            prompt_pending = true;
            break;
        }
        line += static_cast<char>(ch);
    }
}
