#include <iostream>
#include <fstream>
#include <iterator>
#include "XenoLanguage.h"
HostSerial Serial;
void runRuntimeTests();
void runDataTests();
int main() {
    runDataTests();
    runRuntimeTests();
    int checks=0;
    auto expect = [&](const char* name, const String& source, const std::string& expected, fs::FS* fs=nullptr) {
        XenoLanguage language;
        if (fs) language.setFileSystem(*fs);
        Serial.output.clear();
        bool ok=language.compile_and_run(source);
        if (!ok || Serial.output != "\n"+expected+"\n") {
            language.printCompiledCode();
            std::cerr << name << " failed: " << Serial.output << "\n";
            std::exit(1);
        }
        ++checks;
    };
    expect("arithmetic", "set x 2 + 3 * 4\nprint $x", "14\n");
    expect("branches", "if 1 < 2 then\nprint yes\nelse\nprint no\nendif", "yes\n");
    expect("else if", "if false then\nprint no\nelse if true then\nprint yes\nelse\nprint no\nendif", "yes\n");
    expect("loops", "set x 0\nfor i = 1 to 5\nset x x + i\nendfor\nwhile x < 17\nset x x + 1\nendwhile\nprint $x", "17\n");
    expect("math", "import math\nset x max(abs(-3), min(7, 4)) + sqrt(16)\nprint $x", "8.00\n");
    expect("logic", "set x 1 < 2 && 3 > 2 || false\nprint $x", "true\n");
    expect("int minimum", "set x -2147483648\nprint $x", "-2147483648\n");
    expect("fast power", "set x 1 ^ 2147483647\nprint $x", "1\n");
    expect("unary", "set x -2 * 3 + -4\nprint $x", "-10\n");
    expect("factorial", "func fact(n)\nif n <= 1 then\nreturn 1\nendif\nreturn n * fact(n - 1)\nendfunc\nset x fact(6)\nprint $x", "720\n");
    expect("locals", "set n 99\nfunc sum(n)\nset saved n\nif n <= 0 then\nreturn 0\nendif\nset rest sum(n - 1)\nreturn saved + rest\nendfunc\nset x sum(5)\nprint $x\nprint $n", "15\n99\n");
    expect("empty return", "func zero()\nreturn\nendfunc\nset x 10 + zero()\nprint $x", "10\n");
    expect("relocated functions", "func first(n)\nreturn n + 1\nendfunc\nfunc second(n)\nset total 0\nfor i = 1 to n\nset total total + first(i)\nendfor\nreturn total\nendfunc\nset x second(3)\nprint $x", "9\n");
    fs::FS fs;
    fs.files["/math.xeno"]="func twice(n)\nreturn n * 2\nendfunc\nset factor 3";
    expect("import functions", "import /math.xeno\nset x twice(factor)\nprint $x", "6\n", &fs);
    expect("comments", "print \"https://example.com\" // comment", "https://example.com\n");
    expect("forward calls", "set x later(4)\nprint $x\nfunc later(n)\nreturn n + 2\nendfunc", "6\n");
    expect("mutual recursion", "func even(n)\nif n == 0 then\nreturn true\nendif\nreturn odd(n - 1)\nendfunc\nfunc odd(n)\nif n == 0 then\nreturn false\nendif\nreturn even(n - 1)\nendfunc\nset x even(10)\nprint $x", "true\n");
    expect("fibonacci", "func fib(n)\nif n <= 1 then\nreturn n\nendif\nreturn fib(n - 1) + fib(n - 2)\nendfunc\nset x fib(8)\nprint $x", "21\n");
    expect("default return", "func zero()\nendfunc\nset x 42 + zero()\nprint $x", "42\n");
    expect("frame cleanup", "func f()\npush 123\nreturn 2\nendfunc\nset x 10 + f()\nprint $x", "12\n");
    expect("empty loops", "for i = 3 to 1\nprint no\nendfor\nprint yes", "yes\n");
    expect("trigonometry", "import math\nset x sin(0) + cos(0) + tan(0)\nprint $x", "1.00\n");
    expect("library constants", "import math\nset x M_PI > 3 && M_E < 3\nprint $x", "true\n");
    expect("arrays library", "import arrays\narray new a 3\narray set a 1 7\nset x get(a, 1) + len(a)\nprint $x", "10\n");
    expect("time library", "import time\nsleep(0)\nset x millis() >= 0\nprint $x", "true\n");
    expect("strings", "set x \"привет\" + \"!\"\nprint $x", "привет!\n");
    expect("repeat built-in import", "import math\nimport math\nset x abs(-2)\nprint $x", "2\n");
    fs.files["/lib/a.xeno"] = "import ../other/b\nfunc from_a(n)\nreturn from_b(n) + 1\nendfunc";
    fs.files["/other/b.xeno"] = "import ../lib/a\nfunc from_b(n)\nreturn n * 2\nendfunc";
    expect("nested cyclic imports", "import lib/a\nimport ./lib/a.xeno\nset x from_a(3)\nprint $x", "7\n", &fs);
    fs.files["/empty.xeno"] = "";
    expect("empty import", "import empty\nprint yes", "yes\n", &fs);
    {
        XenoLanguage language;
        language.setFileSystem(fs);
        language.setImportCount(1);
        Serial.output.clear();
        if (!language.compile_and_run("import empty\nimport ./empty.xeno\nprint yes")) return 1;
        ++checks;
    }
    {
        XenoLanguage language;
        XenoLibrary custom;
        custom.name = "custom";
        XenoNativeFunction twice;
        twice.name = "doubleIt";
        twice.parameters = {TYPE_INT};
        twice.result_type = TYPE_INT;
        twice.invoke = [](XenoNativeContext&, const std::vector<XenoValue>& args, XenoValue& value, String&) {
            value = XenoValue::makeInt(args[0].int_val * 2); return true;
        };
        custom.functions.push_back(twice);
        if (!language.registerLibrary(custom) || language.registerLibrary(custom)) return 1;
        for (int i = 0; i < 2; ++i) {
            Serial.output.clear();
            if (!language.compile_and_run("import custom\nset x doubleIt(9)\nprint $x") || Serial.output != "\n18\n\n") return 1;
            ++checks;
        }
    }
    {
        XenoLanguage language;
        language.addAllowedPin(2);
        Serial.output.clear();
        if (!language.compile_and_run("import gpio\npinMode(2, GPIO_OUTPUT)\ndigitalWrite(2, 1)\nanalogWrite(2, 128)\nset x digitalRead(2) + analogRead(2)\nprint $x") ||
            Serial.output != "\n0\n\n") return 1;
        ++checks;
    }
    for (const char* bad : {
        "set x 1 / 0", "set x 100000000000000000000000000000.0 ^ 20.0", "import math\nset x sqrt(-1)", "import math\nset x pow(2, 32)",
        "func f(x)\nreturn f(x)\nendfunc\nset x f(1)",
        "import arrays\narray new a 1\nset x get(a, 2)",
        "func f()\nreturn true\nendfunc\nset x f() * 2",
        "func f()\nreturn true\nendfunc\nimport math\nset x sin(f())",
        "import gpio\nset x digitalRead(256)", "import time\nsleep(-1)",
        "func f()\npop\nendfunc\nset x 10 + f()", "push 2147483647\npush 1\nadd"
    }) {
        XenoLanguage language;
        Serial.output.clear();
        if (language.compile_and_run(bad)) { std::cerr << "Accepted runtime error: " << bad << "\n"; return 1; }
        ++checks;
    }
    for (const char* bad: {"set x 1 2", "if true then junk\nendif", "if true then\nelse junk\nendif", "halt extra", "delay nope", "set true 5", "func f()\nendfunc extra", "if true then\nwhile true\nendif\nendwhile", "import gpio\nanalogread 256", "set x abs(1)", "import math\nfunc abs(x)\nendfunc", "func f(a,)\nendfunc", "func f(,a)\nendfunc", "func f() junk\nendfunc", "set x max(1,)", "set x 2147483648", "import math\nset x abs()", "import math\nset x max(1,2,3)", "set x (1 + 2", "if true then\nprint bad", "func x()\nreturn 1", "return 1", "endfunc", "wat", "func x(a,a)\nendfunc", "set x \"oops"}) {
        XenoLanguage language;
        Serial.output.clear();
        if (language.compile_and_run(bad)) { std::cerr << "Accepted invalid source: " << bad << "\n"; return 1; }
        ++checks;
    }
    for (const char* path : {
        "examples/bool/bool.ino", "examples/comparison/comparison.ino", "examples/float_string/float_string.ino",
        "examples/loops/loops.ino", "examples/math/math.ino", "examples/math2/math2.ino",
        "examples/benchmark/benchmark.ino", "examples/input_max_min/input_max_min.ino",
        "examples/standard_libraries/standard_libraries.ino"
    }) {
        std::ifstream file(path);
        if (!file) return 1;
        std::string contents((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        size_t start = 0;
        while ((start = contents.find("R\"(", start)) != std::string::npos) {
            start += 3;
            size_t end = contents.find(")\"", start);
            if (end == std::string::npos) return 1;
            XenoLanguage language;
            std::vector<uint8_t> pins;
            for (int pin = 0; pin < 256; ++pin) pins.push_back(pin);
            language.setAllowedPins(pins);
            Serial.output.clear();
            if (!language.compile(contents.substr(start, end - start).c_str())) {
                std::cerr << "Example compile failed: " << path << "\n" << Serial.output;
                return 1;
            }
            start = end + 2;
            ++checks;
        }
    }
    std::cout << "Passed " << checks << " regression cases\n";
}
