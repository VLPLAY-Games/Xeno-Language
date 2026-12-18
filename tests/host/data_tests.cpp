#include "XenoLanguage.h"
#include "XenoRepl.h"
#include <iostream>
#include <cstdlib>
namespace {
void require(bool ok,const char* name) { if(!ok) { std::cerr<<"Data test failed: "<<name<<"\n"<<Serial.output; std::exit(1); } }
}
void runDataTests() {
    auto run=[](const char* source,const std::string& expected) {
        XenoLanguage x; Serial.output.clear(); require(x.compile_and_run(source),source);
        require(Serial.output=="\n"+expected+"\n",source);
    };
    run("print = 9223372036854775807i64\nprint = 18446744073709551615u64\nprint = -9223372036854775808i64", "9223372036854775807\n18446744073709551615\n-9223372036854775808\n");
    run("func inc(n:int64):int64\nreturn n + 1i64\nendfunc\nprint = inc(2147483647)\nfunc nothing():void\nreturn\nendfunc\nprint = nothing() == null", "2147483648\ntrue\n");
    run("import types\nset n:int64 7\nset n n + 2i64\nprint $n\nprint = types.double(9i64) / 2f64\nprint = 1e-3f64", "9\n4.5\n0.001\n");
    run("import bytes\nset b bytes.new(16)\nbytes.writeU64(b, 0, 18446744073709551615u64)\nprint = bytes.readU64(b, 0)\nbytes.writeI64(b, 8, -9223372036854775808i64)\nprint = bytes.readI64(b, 8)\nbytes.copy(b, 1, b, 0, 7)\nprint = bytes.get(b, 7)", "18446744073709551615\n-9223372036854775808\n255\n");
    run("import records\nset p records.typed(\"Point\", \"x:int64,label:string\")\nset p.x 9\nset p.label \"hello\"\nprint = p.x + 1i64\nprint = p.label", "10\nhello\n");
    run("import records\nset parent records.new()\nset child records.new()\nset parent.child child\nset parent.child.value 42\nprint = parent.child.value\nset child.parent parent\nprint = records.has(child, \"parent\")", "42\ntrue\n");
    run("import strings as s\nimport arrays\nprint = s.length(\"Привет 🌍\")\nprint = s.bytes(\"Привет 🌍\")\nprint = s.slice(\"Привет 🌍\", 7, 1)\nprint = s.find(\"Привет\", \"вет\", 0)\nset parts s.split(\"a,,б\", \",\")\nprint = s.join(parts, \"|\")\nprint = s.replace(\"abab\", \"ab\", \"🌍\")", "8\n17\n🌍\n3\na||б\n🌍🌍\n");
    {
        XenoLanguage x; fs::FS fs; fs.dirs.insert("/sandbox");
        require(x.configureFiles(fs,"/sandbox",true),"file configuration");
        require(x.configureNVS("test",true),"NVS configuration"); Serial.output.clear();
        require(x.compile_and_run("import files as f\nimport bytes as b\nimport nvs\nset h f.open(\"hello.bin\", \"w\")\nf.write(h, b.fromString(\"hello\"))\nf.close(h)\nset h f.open(\"hello.bin\", \"r\")\nprint = b.toString(f.read(h, 100))\nf.close(h)\nnvs.set(\"wide\", 18446744073709551615u64)\nprint = nvs.get(\"wide\", null)"),"files/NVS roundtrip");
        require(Serial.output=="\nhello\n18446744073709551615\n\n" && fs.files["/sandbox/hello.bin"]=="hello", "file data");
        Serial.output.clear(); require(x.compile_and_run("import nvs\nprint = nvs.get(\"wide\", null)"),"NVS persistence across compilations");
        require(Serial.output=="\n18446744073709551615\n\n", "NVS exactness");
        require(!x.compile_and_run("import files\nfiles.open(\"../escape\", \"w\")"),"path escape rejected");
        require(x.configureFiles(fs,"/sandbox",false),"readonly configuration");
        require(!x.compile_and_run("import files\nfiles.open(\"x\", \"w\")"),"readonly enforced");
        require(!x.compile_and_run("import power\npower.light(1u64)"),"power opt in");
    }
    {
        XenoLanguage x; Serial.output.clear();
        require(x.evaluate("set counter 1"),"session initial");
        require(x.evaluate("set counter counter + 1"),"session update");
        require(x.evaluate("func add(n:int):int\nreturn n + counter\nendfunc"),"session definition");
        require(x.evaluate("print = add(10)"),"session call");
        require(Serial.output=="12\n", "no history replay");
        require(!x.evaluate("set bad ???"),"invalid session chunk");
        Serial.output.clear(); require(x.evaluate("print $counter"),"session survives compile failure");
        require(Serial.output=="2\n", "session keeps values");
        x.resetSession(); require(x.getGlobals().empty(),"session reset");
    }
    for(const char* source:{
        "print = 9223372036854775807i64 + 1i64", "print = 18446744073709551615u64 + 1u64", "print = 0u64 - 1u64",
        "print = 1u64 + 1", "import types\nprint = types.int(2147483648i64)",
        "func f(x:string):int\nreturn 1\nendfunc\nf(1)", "func f():int\nendfunc\nf()",
        "import bytes\nset b bytes.new(1)\nbytes.set(b, 0, 256)",
        "import records\nset p records.typed(\"P\", \"x:int\")\nset p.x \"wrong\"",
        "import records\nset p records.typed(\"P\", \"x:int\")\nset p.other 1",
        "import strings\nprint = strings.slice(\"abc\", 3, 1)"
    }) { XenoLanguage x; Serial.output.clear(); require(!x.compile_and_run(source),source); }
    {
        XenoLanguage x; XenoRepl repl(x);
        Serial.input="set x 3\nx + 4\n.quit\n"; Serial.input_pos=0; Serial.output.clear();
        repl.begin();
        for(unsigned i=0;i<1000 && repl.isActive();++i) repl.poll();
        require(!repl.isActive() && Serial.output.find("7\n")!=std::string::npos, "Serial REPL persistence");
        Serial.input.clear(); Serial.input_pos=0;
    }
    std::cout<<"Passed extended type, data, storage and session tests\n";
}
