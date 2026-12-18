// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0

#ifndef SRC_XENO_RUNTIME_XENO_GPIO_EVENTS_H_
#define SRC_XENO_RUNTIME_XENO_GPIO_EVENTS_H_
#include "xeno_events.h"
class XenoGPIOEvents {
    struct Binding {
        XenoEventQueue* queue = nullptr;
        int pin = -1;
        int32_t event = 0;
    };
    Binding bindings[8];
#ifdef ARDUINO_ARCH_ESP32
    static void ARDUINO_ISR_ATTR interrupt(void* argument);
#endif
 public:
    ~XenoGPIOEvents() {
        reset();
    }
    bool attach(XenoEventQueue& queue, int pin, int32_t event, int mode);
    bool detach(int pin);
    void reset();
};
#endif
