// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0

#include "xeno_events.h"
XenoEventQueue::XenoEventQueue() {
#ifdef ARDUINO_ARCH_ESP32
    queue = xQueueCreateStatic(CAPACITY, sizeof(XenoEvent), storage, &queue_state);
#endif
}
bool XenoEventQueue::post(XenoEvent event) {
#ifdef ARDUINO_ARCH_ESP32
    if (xQueueSend(queue, &event, 0) == pdTRUE)
        return true;
#else
    std::lock_guard<std::mutex> lock(mutex);
    if (count < CAPACITY) {
        storage[(head + count++) % CAPACITY] = event;
        return true;
    }
#endif
    ++dropped_count;
    return false;
}
#ifdef ARDUINO_ARCH_ESP32
bool ARDUINO_ISR_ATTR XenoEventQueue::postFromISR(
#else
bool XenoEventQueue::postFromISR(
#endif
    XenoEvent event, bool* wake) {
#ifdef ARDUINO_ARCH_ESP32
    BaseType_t higher = pdFALSE;
    bool result = xQueueSendFromISR(queue, &event, &higher) == pdTRUE;
    if (wake)
        *wake = higher == pdTRUE;
    if (!result)
        ++dropped_count;
    return result;
#else
    if (wake)
        *wake = false;
    return post(event);
#endif
}
bool XenoEventQueue::receive(XenoEvent& event) {
#ifdef ARDUINO_ARCH_ESP32
    return xQueueReceive(queue, &event, 0) == pdTRUE;
#else
    std::lock_guard<std::mutex> lock(mutex);
    if (!count)
        return false;
    event = storage[head];
    head = (head + 1) % CAPACITY;
    --count;
    return true;
#endif
}
void XenoEventQueue::clear() {
#ifdef ARDUINO_ARCH_ESP32
    xQueueReset(queue);
#else
    std::lock_guard<std::mutex> lock(mutex);
    head = count = 0;
#endif
    dropped_count = 0;
}
