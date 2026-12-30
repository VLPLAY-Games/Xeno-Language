#include <XenoLanguage.h>
#include <esp_heap_caps.h>
#include <esp_task_wdt.h>

XenoLanguage xeno;
uint32_t processed = 0, expected = 0, baseline = 0, previous_report = 0;
uint32_t failures = 0;
bool pending = false;
bool handlers_ready = false;
uint32_t pending_sequence = 0;

void setup() {
    Serial.begin(115200);
    delay(1000);
    if (esp_task_wdt_status(nullptr) == ESP_ERR_INVALID_STATE) {
        esp_task_wdt_config_t config = {};
        config.timeout_ms = 5000;
        config.trigger_panic = true;
        esp_task_wdt_init(&config);
    }
    if (esp_task_wdt_status(nullptr) != ESP_OK) esp_task_wdt_add(nullptr);
    xeno.setMemoryLimit(96 * 1024);
    xeno.setMaxInstructions(1000);  // Per event callback; a long event service remains bounded.
    xeno.setWatchdogHook(XenoLanguage::feedTaskWatchdog);
    XenoLibrary test;
    test.name = "probe";
    XenoNativeFunction observe;
    observe.name = "observe";
    observe.parameters = {TYPE_INT};
    observe.result_type = TYPE_INT;
    observe.invoke = [](XenoNativeContext&, const std::vector<XenoValue>& args, XenoValue& result, String& error) {
        if (static_cast<uint32_t>(args[0].int_val) != expected) { error = "Event sequence mismatch"; return false; }
        ++expected; ++processed; result = XenoValue::makeInt(0); return true;
    };
    test.functions.push_back(observe);
    XenoNativeFunction ready;
    ready.name = "ready";
    ready.result_type = TYPE_INT;
    ready.invoke = [](XenoNativeContext&, const std::vector<XenoValue>&, XenoValue& result, String&) {
        handlers_ready = true;
        result = XenoValue::makeInt(0);
        return true;
    };
    test.functions.push_back(ready);
    bool ok = xeno.registerLibrary(test) && xeno.compile(R"(
        import events as e
        import probe
        namespace soak
        func handle(value)
            array new temporary 128
            set text "event:" + value
            set valid false && (1 / 0)
            for i = 1 to 4
                if i == 2 then
                    continue
                endif
                if i == 4 then
                    break
                endif
            endfor
            observe(value)
        endfunc
        endnamespace
        e.on(99, "soak.handle")
        ready()
    )") && xeno.begin();
    Serial.println(ok ? "XENO_SOAK_READY" : "XENO_SOAK_FAIL start");
    if (!ok) ++failures;
}
void loop() {
    if (!failures && xeno.isRunning()) {
        // Main code must subscribe before the first event is posted.
        if (!handlers_ready) xeno.tick(256, 2000);
        for (unsigned i = 0; handlers_ready && i < 8; ++i) {
            if (!pending) {
                pending_sequence = expected;
                if (!xeno.postEvent(99, pending_sequence)) { ++failures; break; }
                pending = true;
            }
            xeno.tick(256, 2000);
            if (expected != pending_sequence) pending = false;
            if (xeno.hasError()) { ++failures; break; }
        }
    }
    uint32_t now = millis();
    if (static_cast<uint32_t>(now - previous_report) >= 1000) {
        previous_report = now;
        xeno.collectGarbage();
        uint32_t free_heap = heap_caps_get_free_size(MALLOC_CAP_8BIT);
        if (!baseline && now >= 30000) baseline = free_heap;
        if (baseline && free_heap + 8192 < baseline) ++failures;
        if (!heap_caps_check_integrity_all(false)) ++failures;
        Serial.printf("XENO_SOAK ms=%lu events=%lu vm=%u heap=%lu dropped=%lu failures=%lu\n",
                      static_cast<unsigned long>(now), static_cast<unsigned long>(processed),
                      static_cast<unsigned>(xeno.getMemoryUsage()), static_cast<unsigned long>(free_heap),
                      static_cast<unsigned long>(xeno.getDroppedEvents()), static_cast<unsigned long>(failures));
    }
    delay(1);
}
