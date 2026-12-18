#include <XenoLanguage.h>

XenoLanguage xeno;

void setup() {
    Serial.begin(115200);
    xeno.addAllowedPin(2);
    const char* program = R"(
        import math
        import arrays
        import gpio
        import time

        func factorial(n)
            if n <= 1 then
                return 1
            endif
            return n * factorial(n - 1)
        endfunc

        set result factorial(6)
        print $result
        set root sqrt(result)
        print $root
        array new values 2
        array set values 0 result
        set first get(values, 0)
        print $first
        pinMode(2, GPIO_OUTPUT)
        digitalWrite(2, 1)
        sleep(100)
        digitalWrite(2, 0)
    )";
    if (!xeno.compile_and_run(program)) Serial.println("Xeno program failed");
}

void loop() {
    delay(1000);
}
