#include <XenoLanguage.h>
#include <esp_task_wdt.h>
#include <WiFi.h>
XenoLanguage xeno;
constexpr int NETWORK_EVENT = 200;

void scriptTask(void*) {
    // Configure the TWDT globally in the host firmware if it is not initialized.
    bool subscribed = esp_task_wdt_add(nullptr) == ESP_OK;
    xeno.setWatchdogHook(XenoLanguage::feedTaskWatchdog);
    if (xeno.compile(R"(
        import events as e
        func network(status)
            print $status
        endfunc
        e.on(200, "network")
    )") && xeno.begin()) {
        while (xeno.isRunning()) {
            xeno.tick(128, 1000);
            vTaskDelay(1);
        }
    }
    if (subscribed) esp_task_wdt_delete(nullptr);
    vTaskDelete(nullptr);
}
void setup() {
    Serial.begin(115200);
    // Callbacks enqueue integer payloads; they never execute script code.
    WiFi.onEvent([](WiFiEvent_t event) {
        if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) xeno.postEvent(NETWORK_EVENT, 1);
        if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) xeno.postEvent(NETWORK_EVENT, 0);
    });
    // Credentials and WiFi.begin() belong to the embedding firmware.
    xTaskCreate(scriptTask, "xeno", 12288, nullptr, 1, nullptr);
}
void loop() { delay(1000); }
