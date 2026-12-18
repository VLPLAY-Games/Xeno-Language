#include <XenoLanguage.h>
#include <LittleFS.h>
XenoLanguage xeno;
void setup() {
    Serial.begin(115200);
    if (!LittleFS.begin(false)) { Serial.println("Mount LittleFS first; no automatic formatting"); return; }
    xeno.setFileSystem(LittleFS);
    xeno.configureFiles(LittleFS, "/", true);
    xeno.configureNVS("xeno-demo", true);
    // Physical sleep remains disabled unless the embedding firmware opts in.
    if (!xeno.compile_and_run(R"(
        import files as f
        import nvs
        import bytes as b
        import records as r
        import strings as s
        func increment(n:uint64):uint64
            return n + 1u64
        endfunc
        set count:uint64 increment(nvs.get("boots", 0u64))
        nvs.set("boots", count)
        set reading r.typed("Reading", "sequence:uint64,label:string")
        set reading.sequence count
        set reading.label "ESP32 🌍"
        print = reading.sequence
        print = s.length(reading.label)
        set file f.open("reading.txt", "w")
        f.write(file, b.fromString(reading.label))
        f.close(file)
        set file f.open("reading.txt", "r")
        print = b.toString(f.read(file, 256))
        f.close(file)
    )")) Serial.println("Xeno program failed");
}
void loop() { delay(1000); }
