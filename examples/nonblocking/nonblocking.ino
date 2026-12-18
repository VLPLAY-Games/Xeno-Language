#include <XenoLanguage.h>
XenoLanguage xeno;
void setup() {
    Serial.begin(115200);
    xeno.setMemoryLimit(96 * 1024);
    xeno.setWatchdogHook(XenoLanguage::feedTaskWatchdog);
    if (!xeno.compile(R"(
        import events as e
        import time as t
        func timer(id)
            print "timer fired"
            e.off(100)
        endfunc
        e.on(100, "timer")
        t.after(1000, 100)
        print "main remains responsive"
        t.sleep(100)
        print "sleep finished"
    )") || !xeno.begin()) Serial.println("Xeno start failed");
}
void loop() {
    // Firmware can service other work between slices, including during sleep/input.
    if (xeno.isRunning()) xeno.tick(128, 1000);
    delay(1);
}
