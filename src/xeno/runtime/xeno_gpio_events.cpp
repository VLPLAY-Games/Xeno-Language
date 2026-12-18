// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0

#include "xeno_gpio_events.h"
#ifdef ARDUINO_ARCH_ESP32
#include <driver/gpio.h>
void ARDUINO_ISR_ATTR XenoGPIOEvents::interrupt(void* argument) {
    auto* binding = static_cast<Binding*>(argument);
    bool wake = false;
    binding->queue->postFromISR({binding->event, binding->pin}, &wake);
    if (wake)
        portYIELD_FROM_ISR();
}
#endif
bool XenoGPIOEvents::attach(XenoEventQueue& queue, int pin, int32_t event, int mode) {
    if (mode != RISING && mode != FALLING && mode != CHANGE)
        return false;
#ifdef ARDUINO_ARCH_ESP32
    if (pin < 0 || pin >= SOC_GPIO_PIN_COUNT || !GPIO_IS_VALID_GPIO(pin))
        return false;
#endif
    for (const auto& binding : bindings)
        if (binding.pin == pin)
            return false;
    for (auto& binding : bindings)
        if (binding.pin < 0) {
            binding.queue = &queue;
            binding.pin = pin;
            binding.event = event;
#ifdef ARDUINO_ARCH_ESP32
            attachInterruptArg(pin, interrupt, &binding, mode);
#endif
            return true;
        }
    return false;
}
bool XenoGPIOEvents::detach(int pin) {
    for (auto& binding : bindings)
        if (binding.pin == pin) {
#ifdef ARDUINO_ARCH_ESP32
            detachInterrupt(pin);
#endif
            binding.pin = -1;
            binding.queue = nullptr;
            return true;
        }
    return false;
}
void XenoGPIOEvents::reset() {
    for (auto& binding : bindings)
        if (binding.pin >= 0)
            detach(binding.pin);
}
