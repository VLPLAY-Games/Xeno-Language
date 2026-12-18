#pragma once
#include <Arduino.h>
#include <map>
#include <memory>
#include <set>
#include <vector>
class File {
    struct State { String* content=nullptr; size_t pos=0; bool valid=false, writable=false, directory=false; String name; std::vector<String> entries; size_t next=0; };
    std::shared_ptr<State> state;
 public:
    File() = default;
    File(String* content,const String& name,bool writable,bool append) { state.reset(new State()); state->content=content; state->name=name; state->valid=true; state->writable=writable; state->pos=append?content->length():0; }
    static File directory(const String& name,const std::vector<String>& entries) { File f; f.state.reset(new State()); f.state->name=name; f.state->directory=true; f.state->valid=true; f.state->entries=entries; return f; }
    explicit operator bool() const { return state && state->valid; }
    bool available() const { return *this && !state->directory && state->pos<state->content->length(); }
    int read() { return available()?static_cast<unsigned char>((*state->content)[state->pos++]):-1; }
    size_t read(uint8_t* out,size_t count) { size_t n=0; while(n<count && available()) out[n++]=read(); return n; }
    size_t write(const uint8_t* data,size_t count) { if(!*this || !state->writable) return 0; for(size_t i=0;i<count;++i) { if(state->pos<state->content->length()) (*state->content)[state->pos]=static_cast<char>(data[i]); else *state->content+=static_cast<char>(data[i]); ++state->pos; } return count; }
    size_t size() const { return *this && state->content ? state->content->length():0; }
    size_t position() const { return *this?state->pos:0; }
    bool seek(uint32_t pos) { if(!*this || pos>size()) return false; state->pos=pos; return true; }
    bool isDirectory() const { return *this && state->directory; }
    const char* name() const { return state?state->name.c_str():""; }
    File openNextFile() { if(!isDirectory() || state->next>=state->entries.size()) return File(); File f=directory(state->entries[state->next++],{}); return f; }
    void flush() {}
    void close() { if(state) state->valid=false; }
};
namespace fs {
class FS {
 public:
    std::map<String,String> files;
    std::set<String> dirs={"/"};
    File open(const String& name,const char* mode) {
        if(dirs.count(name)) {
            std::vector<String> entries; String prefix=name.endsWith("/")?name:name+"/";
            for(const auto& item:files) if(item.first.startsWith(prefix) && item.first.substring(prefix.length()).indexOf('/')<0) entries.push_back(item.first.substring(prefix.length()));
            return File::directory(name,entries);
        }
        bool writable=String(mode)!="r"; auto it=files.find(name);
        if(it==files.end() && !writable) return File();
        if(String(mode)=="w") files[name]="";
        return File(&files[name],name,writable,String(mode)=="a");
    }
    bool exists(const String& name) { return files.count(name)||dirs.count(name); }
    bool remove(const String& name) { return files.erase(name); }
    bool rename(const String& from,const String& to) { auto it=files.find(from); if(it==files.end()) return false; files[to]=it->second; files.erase(it); return true; }
    bool mkdir(const String& name) { return dirs.insert(name).second; }
    bool rmdir(const String& name) { return dirs.erase(name); }
};
}
