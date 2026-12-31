#include <XenoLanguage.h>
#include <Preferences.h>
#include <LittleFS.h>
#include <esp_sleep.h>
XenoLanguage x;
Preferences stages;
uint32_t phase = 0;
unsigned checks = 0;
bool failed = false;
void check(bool ok, const char* label) {
  Serial.printf("HIL_%s %s\n", ok ? "PASS" : "FAIL", label);
  if (!ok) failed = true;
}
bool run(const char* label, const char* code) {
  bool ok=x.compile_and_run(code); check(ok,label);return ok;
}
void setup() {
 Serial.begin(115200); delay(2500);
 stages.begin("xeno-hil-stage",false);phase=stages.getUInt("phase",0);
 Serial.printf("HIL_BOOT phase=%lu cause=%d\n",(unsigned long)phase,(int)esp_sleep_get_wakeup_cause());
 x.setMemoryLimit(96*1024); x.configureNVS("xeno-hil",true); x.allowPower(true);
 XenoLibrary p; p.name="probe"; XenoNativeFunction a; a.name="check"; a.parameters={TYPE_BOOL};a.result_type=TYPE_INT;
 a.invoke=[](XenoNativeContext&,const std::vector<XenoValue>& args,XenoValue& value,String& error) {
  if (!args[0].bool_val) { error="HIL assertion failed";return false; }
  ++checks;value=XenoValue::makeInt(0);return true;
 };p.functions.push_back(a);x.registerLibrary(p);
 if(phase==2) {
  run("deep-wakeup-NVS",R"(
   import probe
   import nvs
   check(nvs.get("wide",null) == 18446744073709551615u64)
   nvs.remove("wide")
  )");
  check(esp_sleep_get_wakeup_cause()==ESP_SLEEP_WAKEUP_TIMER,"timer-wakeup-cause");
  stages.clear();stages.end();phase=0;
 } else if(phase==1) {
  run("NVS-after-software-reset", "import probe\nimport nvs\ncheck(nvs.get(\"wide\",null)==18446744073709551615u64)");
  if(!failed) {
   stages.putUInt("phase",2);stages.end();
   Serial.println("HIL_DEEP_SLEEP");Serial.flush();delay(100);
   run("deep-sleep","import power\npower.deep(1000000u64)");
   check(false,"deep-sleep-returned");
  }
 } else {
  phase=0;
  run("functions-types-data",R"(
   import probe
   import math as m
   import bytes as b
   import records as r
   import strings as s
   func fact(n:int):int
    if n <= 1 then
     return 1
    endif
    return n * fact(n-1)
   endfunc
   check(fact(7)==5040)
   check(even(10))
   func even(n)
    if n==0 then
     return true
    endif
    return odd(n-1)
   endfunc
   func odd(n)
    if n==0 then
     return false
    endif
    return even(n-1)
   endfunc
   check(!(false && (1/0)))
   check(true || (1/0))
   check(m.sqrt(81)==9)
   set packet b.new(16)
   b.writeU64(packet,0,18446744073709551615u64)
   b.writeI64(packet,8,-9223372036854775808i64)
   check(b.readU64(packet,0)==18446744073709551615u64)
   check(b.readI64(packet,8)==-9223372036854775808i64)
   set obj r.typed("Reading","value:uint64,label:string")
   set obj.value b.readU64(packet,0)
   set obj.label "Привет 🌍"
   check(obj.value==18446744073709551615u64)
   check(s.length(obj.label)==8)
   check(s.slice(obj.label,7,1)=="🌍")
  )");
  check(!x.compile_and_run("print = 18446744073709551615u64 + 1u64"),"overflow-rejected");
  check(!x.compile_and_run("import bytes\nbytes.get(bytes.new(1), 1)"),"bounds-rejected");
  check(x.evaluate("set counter 1"),"session-initialize");
  check(x.evaluate("set counter counter + 1"),"session-increment");
  check(x.getGlobals()["counter"]=="2","session-no-replay");
  x.resetSession();
  if(LittleFS.begin(false)) {
   LittleFS.mkdir("/xeno-hil");x.configureFiles(LittleFS,"/xeno-hil",true);
   run("LittleFS-roundtrip",R"(
    import files as f
    import bytes as b
    import probe
    set h f.open("test.bin","w")
    f.write(h,b.fromString("Xeno 🌍"))
    f.close(h)
    set h f.open("test.bin","r")
    check(b.toString(f.read(h,64))=="Xeno 🌍")
    f.close(h)
    f.remove("test.bin")
   )");
   LittleFS.rmdir("/xeno-hil");
  } else Serial.println("HIL_SKIP LittleFS unformatted; no data erased");
  run("NVS-write", "import nvs\nnvs.set(\"wide\",18446744073709551615u64)");
  run("light-sleep", "import power\nimport probe\ncheck(power.light(200000u64)==4)");
  delay(2000);
  if(!failed) {
   stages.putUInt("phase",1);stages.end();ESP.restart();
  }
 }
 Serial.printf("HIL_DONE failed=%d checks=%u\n",failed,checks);
}
void loop(){delay(1000);Serial.printf("HIL_STATUS failed=%d checks=%u cause=%d\n",failed,checks,(int)esp_sleep_get_wakeup_cause());}
