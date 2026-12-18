#pragma once
#include <Arduino.h>
#include <map>
class File {
    String content;
    size_t pos=0;
    bool valid=false;
 public:
    File() = default;
    explicit File(const String& s): content(s), valid(true) {}
    explicit operator bool() const { return valid; }
    bool available() const { return valid && pos<content.length(); }
    int read() { return available() ? content[pos++] : -1; }
    void close() { valid=false; }
};
namespace fs {
class FS {
 public:
    std::map<String,String> files;
    File open(const String& name,const char*) { auto it=files.find(name); return it==files.end() ? File() : File(it->second); }
};
}
