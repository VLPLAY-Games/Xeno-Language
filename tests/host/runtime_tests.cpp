#include "XenoLanguage.h"
#include <iostream>
#include <thread>
#include <cstdlib>

namespace {
void require(bool condition, const char* message) {
    if (!condition) { std::cerr << "Runtime test failed: " << message << "\n" << Serial.output; std::exit(1); }
}
struct FakePeripherals : XenoPeripherals {
    unsigned calls = 0;
    bool call(const String& bus, const String& op, XenoNativeContext& context,
              const std::vector<XenoValue>& args, XenoValue& result, String& error) override {
        ++calls;
        if (bus == "uart" && op == "read") { result = XenoValue::makeInt(65); return true; }
        if (bus == "spi" && op == "transfer") {
            // GC can run during native allocation: the input array must stay rooted.
            result = context.make_array(context.arrays[args[0].array_index].size());
            if (result.type != TYPE_ARRAY) { error = "allocation failed"; return false; }
            context.arrays[result.array_index] = context.arrays[args[0].array_index];
            return true;
        }
        result = XenoValue::makeInt(0); return true;
    }
    void reset() override {}
    size_t memoryUsage() const override { return 64; }
};
}
void runRuntimeTests() {
    auto run = [](const char* source, const char* expected) {
        XenoLanguage xeno;
        Serial.output.clear();
        require(xeno.compile_and_run(source), source);
        require(Serial.output == std::string("\n") + expected + "\n", source);
    };
    run("set x false && (1 / 0)\nset y true || (1 / 0)\nprint $x\nprint $y", "false\ntrue\n");
    run("set x false || true && 3 < 4\nprint $x", "true\n");
    run("func f(n)\nreturn n > 0 && (10 / n > 1)\nendfunc\nset x f(0)\nprint $x", "false\n");
    run("set x 0\nfor i = 1 to 5\nif i == 2 then\ncontinue\nendif\nif i == 4 then\nbreak\nendif\nset x x + i\nendfor\nprint $x", "4\n");
    run("set x 0\nwhile x < 5\nset x x + 1\nfor i = 1 to 3\nbreak\nendfor\nif x < 3 then\ncontinue\nendif\nbreak\nendwhile\nprint $x", "3\n");
    run("namespace one\nset value 7\nfunc getValue()\nreturn value\nendfunc\nendnamespace\nnamespace two\nfunc getValue()\nreturn 9\nendfunc\nendnamespace\nset x one.getValue() + two.getValue()\nprint $x", "16\n");
    run("import math as m\nset x m.sqrt(16)\nprint $x\nset y m.M_PI > 3\nprint $y", "4.00\ntrue\n");
    run("namespace outer\nset value 5\nnamespace inner\nimport math as m\nfunc answer()\nreturn value + m.abs(-2)\nendfunc\nendnamespace\nendnamespace\nset x outer.inner.answer()\nprint $x", "7\n");
    {
        XenoLibrary text; text.name = "text";
        for (bool empty : {true, false}) {
            XenoNativeFunction make;
            make.name = empty ? "makeEmpty" : "makeOther";
            make.result_type = TYPE_STRING;
            make.invoke = [empty](XenoNativeContext& context, const std::vector<XenoValue>&, XenoValue& result, String&) {
                result = context.make_string(empty ? "" : "changed"); return true;
            };
            text.functions.push_back(make);
        }
        XenoLanguage xeno; require(xeno.registerLibrary(text), "string module"); Serial.output.clear();
        require(xeno.compile_and_run("import text\nset a makeEmpty()\nset b makeOther()\nprint $a\nprint $b"), "native empty string");
        require(Serial.output == "\n\nchanged\n\n", "live empty string is not a free slot");
    }
    {
        fs::FS files;
        files.files["/values.xeno"] = "set value 2\nfunc add(n)\nreturn n + value\nendfunc";
        XenoLanguage xeno; xeno.setFileSystem(files); Serial.output.clear();
        require(xeno.compile_and_run("import /values as a\nimport /values as b\nset a.value 10\nset x a.add(1) + b.add(1)\nprint $x"), "file alias namespaces");
        require(Serial.output == "\n14\n\n", "file namespaces remain independent");
        require(!xeno.isWaiting(), "finished program is not waiting");
    }
    {
        FakePeripherals backend;
        XenoLanguage xeno;
        xeno.setPeripherals(&backend);
        Serial.output.clear();
        require(xeno.compile_and_run("import uart as u\nimport spi\nimport arrays\nset x u.read(1)\nprint $x\narray new a 2\narray set a 0 42\nset b spi.transfer(a)\nset y get(b, 0)\nprint $y"), "peripheral registry");
        require(Serial.output == "\n65\n42\n\n" && backend.calls == 2, "peripheral calls");
    }
    {
        uint32_t now = 0, us = 0;
        unsigned watchdog = 0;
        XenoLanguage xeno;
        xeno.setClock([&]() { return now; }, [&]() { return us += 10; });
        xeno.setWatchdogHook([&]() { ++watchdog; });
        require(xeno.compile("import time\nsleep(100)\nprint awake"), "compile sleep");
        require(xeno.begin(), "begin sleep");
        Serial.output.clear();
        xeno.tick(1000, 1000);
        require(xeno.isRunning() && xeno.isWaiting() && Serial.output.empty(), "sleep must yield");
        now = 99; xeno.tick(); require(Serial.output.empty(), "early wakeup");
        now = 100; xeno.tick(); require(!xeno.isRunning() && !xeno.hasError() && Serial.output == "awake\n", "wake and finish");
        require(watchdog >= 3, "watchdog hook per slice");
        now = UINT32_MAX - 10;
        require(xeno.compile("delay 20\nprint wrapped") && xeno.begin(), "wraparound begin");
        Serial.output.clear(); xeno.tick(); now = 5; xeno.tick(); require(Serial.output.empty(), "wraparound wait");
        now = 9; xeno.tick(); require(Serial.output == "wrapped\n", "wraparound wake");
    }
    {
        uint32_t now = 0, us = 0;
        XenoLanguage xeno;
        xeno.setClock([&]() { return now; }, [&]() { return us += 10; });
        require(xeno.compile("import events as e\nimport time as t\nfunc onTimer(id)\nprint $id\ne.off(10)\nendfunc\ne.on(10, \"onTimer\")\nt.after(20, 10)"), "compile timer");
        require(xeno.begin(), "begin timer"); Serial.output.clear(); xeno.tick(1000, 10000);
        require(xeno.isRunning() && Serial.output.empty(), "timer does not block");
        now = 20; xeno.tick(1000, 10000);
        require(!xeno.isRunning() && !xeno.hasError() && Serial.output == "1\n", "one-shot event returns cleanly");
    }
    {
        uint32_t now = 0, us = 0;
        XenoLanguage xeno;
        xeno.setClock([&]() { return now; }, [&]() { return us += 10; });
        require(xeno.compile("import events as e\nimport time as t\nfunc onTimer(id)\nprint $id\nt.cancel(id)\ne.off(10)\nendfunc\ne.on(10, \"onTimer\")\nt.every(10, 10)") && xeno.begin(), "periodic timer begin");
        Serial.output.clear(); xeno.tick(1000, 100000);
        now = 100; xeno.tick(1000, 100000);
        require(!xeno.isRunning() && !xeno.hasError() && Serial.output == "1\n", "late periodic timer coalesces and cancels");
        require(xeno.compile("for i = 1 to 1000\nset x i\nendfor") && xeno.begin(), "slice limits begin");
        require(xeno.tick(3, 100000) == 3 && xeno.isRunning(), "instruction slice bound");
        require(xeno.tick(100000, 15) <= 2 && xeno.isRunning(), "cooperative time slice bound");
        xeno.stop();
    }
    {
        XenoLanguage xeno;
        require(xeno.compile("import events as e\nfunc onMessage(value)\nprint $value\ne.off(77)\nendfunc\ne.on(77, \"onMessage\")") && xeno.begin(), "event begin");
        xeno.tick(1000, 10000); Serial.output.clear();
        std::thread producer([&]() { require(xeno.postEvent(77, 123), "thread post"); }); producer.join();
        xeno.tick(1000, 10000);
        require(!xeno.isRunning() && Serial.output == "123\n", "task event dispatch");
    }
    {
        XenoEventQueue queue;
        for (unsigned i = 0; i < XenoEventQueue::CAPACITY; ++i) require(queue.post({1, static_cast<int32_t>(i)}), "queue capacity");
        bool wake = true;
        require(!queue.postFromISR({1, 999}, &wake) && !wake && queue.dropped() == 1, "queue overflow");
        XenoEvent event;
        for (unsigned i = 0; i < XenoEventQueue::CAPACITY; ++i) require(queue.receive(event) && event.value == static_cast<int32_t>(i), "queue FIFO");
    }
    {
        XenoLanguage xeno;
        require(xeno.setMemoryLimit(20000), "memory limit");
        require(xeno.setMaxInstructions(1000000), "instruction limit");
        require(xeno.compile("for i = 1 to 1000\narray new scratch 512\nendfor") && xeno.begin(), "gc begin");
        while (xeno.isRunning()) xeno.tick(1000, 100000);
        require(!xeno.hasError() && xeno.getMemoryUsage() <= 20000, "unreachable arrays reclaimed");
        xeno.stop(); require(xeno.getMemoryUsage() < 20000, "stop releases roots");
        require(xeno.setMemoryLimit(4096), "low memory setting");
        require(xeno.compile("array new a 1024"), "low memory compile");
        require(!xeno.begin() || (xeno.tick(1000, 100000), xeno.hasError()), "memory quota enforced");
    }
    for (const char* source : {"break", "continue", "namespace n\nfunc f()\nnamespace bad\nendfunc\nendnamespace"}) {
        XenoLanguage xeno;
        require(!xeno.compile(source), "invalid control flow rejected");
    }
    {
        uint32_t now = 0, us = 0;
        XenoLanguage xeno;
        xeno.setClock([&]() { return now; }, [&]() { return us += 5; });
        require(xeno.compile("input n\nprint $n") && xeno.begin(), "async input begin");
        Serial.output.clear(); xeno.tick(); require(xeno.isWaiting() && xeno.isRunning(), "input must yield");
        Serial.input = "123\n"; Serial.input_pos = 0; xeno.tick(1000, 10000);
        require(!xeno.hasError() && !xeno.isRunning() && Serial.output.find("123\n") != std::string::npos, "async input completion");
        Serial.input.clear(); Serial.input_pos = 0;
        require(xeno.compile("input n") && xeno.begin(), "input timeout begin"); xeno.tick();
        now = 30000; xeno.tick(); require(xeno.hasError() && !xeno.isRunning(), "input timeout");
    }
    {
        XenoLanguage xeno;
        unsigned observed = 0;
        XenoLibrary monitor; monitor.name = "monitor";
        XenoNativeFunction observe; observe.name = "observe"; observe.parameters = {TYPE_INT}; observe.result_type = TYPE_INT;
        observe.invoke = [&](XenoNativeContext&, const std::vector<XenoValue>& args, XenoValue& result, String&) {
            require(args[0].int_val == static_cast<int32_t>(observed), "soak event order");
            ++observed; result = XenoValue::makeInt(0); return true;
        };
        monitor.functions.push_back(observe); require(xeno.registerLibrary(monitor), "soak module");
        require(xeno.setMemoryLimit(64000) && xeno.setMaxInstructions(1000), "soak limits");
        require(xeno.compile("import events as e\nimport monitor\nfunc handle(v)\narray new temporary 128\nset text \"tick\" + v\nobserve(v)\nendfunc\ne.on(88, \"handle\")") && xeno.begin(), "soak begin");
        xeno.tick(1000, 100000);
        size_t baseline = 0;
        for (unsigned i = 0; i < 10000; ++i) {
            require(xeno.postEvent(88, i), "soak post");
            xeno.tick(1000, 100000);
            require(xeno.isRunning() && !xeno.hasError(), "soak stays alive");
            if (i == 100) baseline = xeno.getMemoryUsage();
        }
        require(observed == 10000 && xeno.getDroppedEvents() == 0, "soak delivery");
        xeno.collectGarbage();
        require(xeno.getMemoryUsage() <= baseline + 4096 && xeno.getMemoryUsage() < 64000, "soak memory plateau");
        xeno.stop(); require(!xeno.isRunning(), "soak cancellation");
    }
    std::cout << "Passed runtime, memory, namespace, event and transport tests\n";
}
