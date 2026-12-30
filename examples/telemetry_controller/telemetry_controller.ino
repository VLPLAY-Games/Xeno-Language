// A bounded, wiring-free controller demo. Sensor values are simulated.
// LittleFS is mounted without formatting; logging is optional.
#include <XenoLanguage.h>
#include <LittleFS.h>

XenoLanguage xeno;
bool filesystem_ready = false;
bool reported = false;

const char* controller = R"(
import math as m
import time as t
import events as e
import bytes as b
import records as r
import strings as s
import types as cast
import files as f
import nvs
import board

namespace app
set config r.typed("Config", "high:double,hysteresis:double,limit:int")
set config.high nvs.get("high", 29f64)
set config.hysteresis 2f64
set config.limit 30
set state r.typed("State", "count:int,slot:int,mean:double,m2:double,alarm:bool,alerts:int,run:uint64,log:bool,sampleTimer:int,reportTimer:int")
set state.count 0
set state.slot 0
set state.mean 0f64
set state.m2 0f64
set state.alarm false
set state.alerts 0
set state.run nvs.get("runs", 0u64) + 1u64
set state.log fsReady()
set state.sampleTimer 0
set state.reportTimer 0
set history b.new(128)
set packet b.new(32)
nvs.set("runs", state.run)

func sensor():double
    // Replace this function with an imported native sensor callback.
    return 24f64 + 8f64 * m.sin(cast.double(state.count) / 3f64)
endfunc

func update(value:double):void
    set state.count state.count + 1
    set delta value - state.mean
    set state.mean state.mean + delta / cast.double(state.count)
    set state.m2 state.m2 + delta * (value - state.mean)
    b.writeF64(history, state.slot * 8, value)
    set state.slot (state.slot + 1) % 16
endfunc

func deviation():double
    if state.count < 2 then
        return 0f64
    endif
    return m.sqrt(state.m2 / cast.double(state.count - 1))
endfunc

func windowMean():double
    set count m.min(state.count, 16)
    set total 0f64
    for i = 0 to count - 1
        set total total + b.readF64(history, i * 8)
    endfor
    if count == 0 then
        return 0f64
    endif
    return total / cast.double(count)
endfunc

func journal(line:string):void
    if state.log then
        set h f.open("telemetry.csv", "a")
        f.write(h, b.fromString(line + "\n"))
        f.close(h)
    endif
endfunc

func alarm(payload:int):void
    set state.alerts state.alerts + 1
    set message "ALARM sample=" + cast.string(payload)
    print = message
    journal(message)
endfunc

func report(timer:int):void
    set line "run=" + cast.string(state.run)
    set line line + ",n=" + cast.string(state.count)
    set line line + ",mean=" + cast.string(state.mean)
    set line line + ",window=" + cast.string(windowMean())
    set line line + ",std=" + cast.string(deviation())
    print = line
    journal(line)
    // A binary telemetry frame: run, latest mean, deviation, window mean.
    b.writeU64(packet, 0, state.run)
    b.writeF64(packet, 8, state.mean)
    b.writeF64(packet, 16, deviation())
    b.writeF64(packet, 24, windowMean())
endfunc

func finish():void
    t.cancel(state.sampleTimer)
    t.cancel(state.reportTimer)
    e.off(100)
    e.off(101)
    e.off(102)
    nvs.set("lastAlerts", state.alerts)
    report(0)
    print = "Controller finished; samples=" + cast.string(state.count)
endfunc

func sample(timer:int):void
    set value sensor()
    update(value)
    if !state.alarm && value >= config.high then
        set state.alarm true
        if !e.emit(102, state.count) then
            print "Alarm queue full"
        endif
    endif
    if state.alarm && value < config.high - config.hysteresis then
        set state.alarm false
    endif
    if state.count >= config.limit then
        finish()
    endif
endfunc

print = s.upperAscii("telemetry controller")
print = "UTF-8 label length: " + cast.string(s.length("Sensor 🌍"))
e.on(100, "app.sample")
e.on(101, "app.report")
e.on(102, "app.alarm")
set state.sampleTimer t.every(200, 100)
set state.reportTimer t.every(1000, 101)
endnamespace
)";

void setup() {
    Serial.begin(115200);
    delay(1500);
    filesystem_ready = LittleFS.begin(false);
    if (filesystem_ready) {
        if (!LittleFS.exists("/xeno-demo")) filesystem_ready = LittleFS.mkdir("/xeno-demo");
        if (filesystem_ready) xeno.configureFiles(LittleFS, "/xeno-demo", true);
    }
    xeno.configureNVS("xeno-demo", true);
    xeno.setMemoryLimit(96 * 1024);
    xeno.setMaxInstructions(10000); // Per main segment / event callback.
    xeno.setWatchdogHook(XenoLanguage::feedTaskWatchdog);
    XenoLibrary board;
    board.name = "board";
    XenoNativeFunction ready;
    ready.name = "fsReady";
    ready.result_type = TYPE_BOOL;
    ready.invoke = [](XenoNativeContext&, const std::vector<XenoValue>&, XenoValue& result, String&) {
        result = XenoValue::makeBool(filesystem_ready);
        return true;
    };
    board.functions.push_back(ready);
    if (!xeno.registerLibrary(board) || !xeno.compile(controller) || !xeno.begin()) {
        Serial.println("Controller start failed");
    }
}
void loop() {
    if (xeno.isRunning()) xeno.tick(256, 2000);
    else if (!reported) {
        reported = true;
        xeno.collectGarbage();
        Serial.printf("Controller error=%d VM=%u peak=%u\n", xeno.hasError(),
            static_cast<unsigned>(xeno.getMemoryUsage()), static_cast<unsigned>(xeno.getPeakMemoryUsage()));
    }
    delay(1);
}
