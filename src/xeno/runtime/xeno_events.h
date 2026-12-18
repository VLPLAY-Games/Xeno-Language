// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0

#ifndef SRC_XENO_RUNTIME_XENO_EVENTS_H_
#define SRC_XENO_RUNTIME_XENO_EVENTS_H_
#include <Arduino.h>

#include <atomic>
#ifdef ARDUINO_ARCH_ESP32
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#else
#include <mutex>
#endif

struct XenoEvent {
    int32_t type;
    int32_t value;
};
// Fixed storage: producers never allocate or call the VM. One consumer owns tick().
class XenoEventQueue {
 public:
    static constexpr unsigned CAPACITY = 32;
    XenoEventQueue();
    bool post(XenoEvent event);
#ifdef ARDUINO_ARCH_ESP32
    bool ARDUINO_ISR_ATTR postFromISR(XenoEvent event, bool* wake = nullptr);
#else
    bool postFromISR(XenoEvent event, bool* wake = nullptr);
#endif
    bool receive(XenoEvent& event);
    void clear();
    uint32_t dropped() const {
        return dropped_count.load();
    }

 private:
    std::atomic<uint32_t> dropped_count{0};
#ifdef ARDUINO_ARCH_ESP32
    StaticQueue_t queue_state;
    alignas(4) uint8_t storage[CAPACITY * sizeof(XenoEvent)];
    QueueHandle_t queue;
#else
    std::mutex mutex;
    XenoEvent storage[CAPACITY];
    unsigned head = 0, count = 0;
#endif
};
#endif
