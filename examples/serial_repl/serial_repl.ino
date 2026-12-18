#include <XenoLanguage.h>
#include <XenoRepl.h>
XenoLanguage xeno;
XenoRepl repl(xeno);
void setup() {
    Serial.begin(115200);
    xeno.setWatchdogHook(XenoLanguage::feedTaskWatchdog);
    repl.begin();
}
void loop() {
    repl.poll();
    delay(1);
}
