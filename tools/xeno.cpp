// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0
#include <XenoLanguage.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <set>
#ifndef _WIN32
#include <poll.h>
#include <unistd.h>
#endif
HostSerial Serial;
namespace {
bool readFile(const std::string& path,std::string& source) {
    std::ifstream file(path,std::ios::binary); if(!file) return false;
    std::vector<char> bytes(65537); file.read(bytes.data(),bytes.size());
    size_t count=static_cast<size_t>(file.gcount()); if(count>65536) return false;
    source.assign(bytes.data(),count); return source.find('\0')==std::string::npos;
}
int depth(const std::string& line) {
    std::istringstream input(line); std::string word; input>>word;
    if(word=="func" || word=="if" || word=="for" || word=="while" || word=="namespace") return 1;
    if(word=="endfunc" || word=="endif" || word=="endfor" || word=="endwhile" || word=="endnamespace") return -1;
    return 0;
}
void usage() {
    std::cout<<"Xeno 1.0.0\nUsage: xeno [--root DIR] [--allow-write] run|check|disasm FILE\n"
             <<"       xeno [--root DIR] [--allow-write] repl\n"
             <<"REPL: .help .quit .reset .globals .gc .load FILE; '= expression' prints a value.\n";
}
}
int main(int argc,char** argv) {
    std::string command, filename, root; bool writable=false;
    for(int i=1;i<argc;++i) {
        std::string arg=argv[i];
        if(arg=="--help" || arg=="-h") { usage(); return 0; }
        if(arg=="--version") { std::cout<<"1.0.0\n"; return 0; }
        if(arg=="--allow-write") { writable=true; continue; }
        if(arg=="--root" && i+1<argc) { root=argv[++i]; continue; }
        if(command.empty()) command=arg; else if(filename.empty()) filename=arg; else { usage(); return 2; }
    }
    if(command.empty()) command="repl";
    if(command!="repl" && command!="run" && command!="check" && command!="disasm") { usage(); return 2; }
    if(command=="repl" && !filename.empty()) { usage(); return 2; }
    if(command!="repl" && filename.empty()) { usage(); return 2; }
    std::error_code ec;
    if(root.empty()) root=filename.empty()?std::filesystem::current_path().string():std::filesystem::absolute(filename).parent_path().string();
    if(!std::filesystem::is_directory(root,ec)) { std::cerr<<"Invalid root directory\n"; return 2; }
    fs::FS filesystem(root);
    XenoLanguage xeno; xeno.setFileSystem(filesystem); xeno.configureFiles(filesystem,"/",writable);
    xeno.configureNVS("xeno-cli",writable); // Host NVS is an in-memory simulation, isolated from firmware flash.
    Serial.capture=false; Serial.writer=[](const String& s) { std::cout.write(s.c_str(),s.length()); std::cout.flush(); };
    Serial.available_callback=[]() {
#ifndef _WIN32
        pollfd fd{STDIN_FILENO,POLLIN,0}; return poll(&fd,1,0)>0?1:0;
#else
        return std::cin.rdbuf()->in_avail()>0?1:0;
#endif
    };
    Serial.read_callback=[]() { return std::cin.get(); };
    auto drive = [&]() {
        while(xeno.isRunning()) {
            xeno.tick(128,1000);
            if(std::cin.eof() && xeno.isWaitingForInput()) { std::cerr<<"End of input while script is waiting\n"; xeno.stop(); return false; }
            if(command=="repl" && xeno.isSessionIdle()) break;
            if(xeno.isRunning()) delay(1);
        }
        return !xeno.hasError();
    };
    auto evaluate = [&](const String& source) {
        while(!xeno.isSessionIdle()) { xeno.tick(1,1000); if(std::cin.eof() && xeno.isWaitingForInput()) return false; }
        return xeno.startEvaluation(source) && drive();
    };
    if(command!="repl") {
        std::string source; if(!readFile(filename,source)) { std::cerr<<"Cannot read source (limit 64 KiB)\n"; return 2; }
        if(!xeno.compile(source.c_str())) return 1;
        if(command=="disasm") { xeno.printCompiledCode(); return 0; }
        if(command=="check") return 0;
        return xeno.begin() && drive()?0:1;
    }
    bool interactive=false;
#ifndef _WIN32
    interactive=isatty(STDIN_FILENO);
#endif
    if(interactive) usage();
    std::string line, chunk; int nesting=0; bool failed=false;
    const std::set<std::string> statements={"set","import","func","if","else","endif","for","endfor","while","endwhile","return","endfunc","namespace","endnamespace","array","print","input","halt","delay","break","continue","push","pop","add","sub","mul","div","mod","printnum","led"};
    while(true) {
        if(interactive) std::cout<<(nesting?"... ":">>> ")<<std::flush;
#ifndef _WIN32
        while(xeno.isRunning()) {
            pollfd fd{STDIN_FILENO,POLLIN,0};
            if(poll(&fd,1,1)>0) break;
            xeno.tick(128,1000);
        }
#endif
        if(!std::getline(std::cin,line)) break;
        if(!nesting && line==".quit") break;
        if(!nesting && line==".help") { usage(); continue; }
        if(!nesting && line==".reset") { xeno.resetSession(); continue; }
        if(!nesting && line==".globals") { for(const auto& v:xeno.getGlobals()) std::cout<<v.first.c_str()<<" = "<<v.second.c_str()<<"\n"; continue; }
        if(!nesting && line==".gc") { std::cout<<xeno.collectGarbage()<<" bytes reclaimed\n"; continue; }
        if(!nesting && line.rfind(".load ",0)==0) { std::string source; if(!readFile(line.substr(6),source) || !evaluate(source.c_str())) failed=true; continue; }
        if(line.empty() && !nesting) continue;
        if(!nesting) {
            std::istringstream input(line); std::string first; input>>first;
            if(first=="=") line="print = "+line.substr(line.find('=')+1);
            else if(first.rfind("//",0)!=0 && !statements.count(first)) line="print = "+line;
        }
        chunk+=line+"\n"; nesting+=depth(line);
        if(nesting>0) continue;
        if(nesting<0 || !evaluate(chunk.c_str())) { failed=true; std::cerr<<"REPL evaluation failed\n"; }
        chunk.clear(); nesting=0;
    }
    if(nesting) { std::cerr<<"Incomplete block\n"; failed=true; }
    xeno.stop(); return failed?1:0;
}
