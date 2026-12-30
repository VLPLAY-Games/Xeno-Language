// Build with XENO_MEMORY_WITH_LANGUAGE=0 and =1 using identical board options.
#include <Arduino.h>
#include <esp_heap_caps.h>
#ifndef XENO_MEMORY_WITH_LANGUAGE
#define XENO_MEMORY_WITH_LANGUAGE 0
#endif
#if XENO_MEMORY_WITH_LANGUAGE
#include <XenoLanguage.h>
XenoLanguage xeno;
#endif
void report(const char* stage) {
    Serial.printf("XENO_MEMORY language=%d stage=%s heap=%u minimum=%u largest=%u sketch=%u\n",
        XENO_MEMORY_WITH_LANGUAGE, stage,
        static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_8BIT)),
        static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT)),
        static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)),
        static_cast<unsigned>(ESP.getSketchSize()));
}
void setup() {
    Serial.begin(115200);
    delay(2500);
    report("setup");
#if XENO_MEMORY_WITH_LANGUAGE
    bool ok = xeno.compile_and_run("");
    xeno.collectGarbage();
    Serial.printf("XENO_EMPTY ok=%d vm=%u peak=%u\n", ok,
        static_cast<unsigned>(xeno.getMemoryUsage()),
        static_cast<unsigned>(xeno.getPeakMemoryUsage()));
#endif
    report("after-empty");
}
void loop() {
    delay(1000);
    report("idle");
}
