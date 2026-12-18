// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <Arduino.h>
#include <filesystem>
#include <fstream>
#include <memory>
#include <vector>
class File {
    struct State {
        std::fstream stream; std::filesystem::path path;
        bool valid=false, directory=false, writable=false;
        std::vector<std::filesystem::path> entries; size_t next=0;
    };
    std::shared_ptr<State> state;
 public:
    File() = default;
    explicit File(const std::filesystem::path& path,const char* mode="r") {
        state=std::make_shared<State>(); state->path=path; std::error_code ec;
        state->directory=std::filesystem::is_directory(path,ec);
        if(state->directory) {
            for(std::filesystem::directory_iterator it(path,ec),end; !ec && it!=end; it.increment(ec)) state->entries.push_back(it->path());
            state->valid=!ec; return;
        }
        std::ios::openmode flags=std::ios::binary;
        if(String(mode)=="r") flags|=std::ios::in;
        else { state->writable=true; flags|=std::ios::out; if(String(mode)=="a") flags|=std::ios::app; else flags|=std::ios::trunc; }
        state->stream.open(path,flags); state->valid=state->stream.is_open();
    }
    explicit operator bool() const { return state && state->valid; }
    bool isDirectory() const { return *this && state->directory; }
    size_t size() const { std::error_code ec; auto n=std::filesystem::file_size(state->path,ec); return ec?0:n; }
    size_t position() { auto p=state->writable?state->stream.tellp():state->stream.tellg(); return p<0?size():static_cast<size_t>(p); }
    bool available() { return *this && !isDirectory() && position()<size(); }
    int read() { return *this?state->stream.get():-1; }
    size_t read(uint8_t* bytes,size_t count) { if(!*this || state->writable) return 0; state->stream.read(reinterpret_cast<char*>(bytes),count); return state->stream.gcount(); }
    size_t write(const uint8_t* bytes,size_t count) { if(!*this || !state->writable) return 0; state->stream.write(reinterpret_cast<const char*>(bytes),count); return state->stream?count:0; }
    bool seek(uint32_t pos) { if(!*this) return false; state->stream.clear(); if(state->writable) state->stream.seekp(pos); else state->stream.seekg(pos); return static_cast<bool>(state->stream); }
    void flush() { if(*this) state->stream.flush(); }
    const char* name() const { static thread_local std::string name; name=state?state->path.filename().string():""; return name.c_str(); }
    File openNextFile() { if(!isDirectory() || state->next>=state->entries.size()) return File(); return File(state->entries[state->next++]); }
    void close() { if(state) { state->stream.close(); state->valid=false; } }
};
namespace fs {
class FS {
    std::filesystem::path root;
    std::filesystem::path resolve(const String& name) const {
        if(root.empty()) return {};
        std::error_code ec;
        std::filesystem::path relative(name.c_str()); if(relative.is_absolute()) relative=relative.relative_path();
        auto path=std::filesystem::weakly_canonical(root/relative,ec); if(ec) return {};
        auto r=root.begin(),p=path.begin(); for(;r!=root.end();++r,++p) if(p==path.end() || *r!=*p) return {};
        auto cursor=root;
        for(const auto& part:relative) {
            cursor/=part; ec.clear();
            if(std::filesystem::is_symlink(cursor,ec)) return {};
        }
        return path;
    }
 public:
    explicit FS(const std::filesystem::path& directory=std::filesystem::current_path()) { std::error_code ec; root=std::filesystem::canonical(directory,ec); if(ec) root.clear(); }
    File open(const String& name,const char* mode) { auto p=resolve(name); return p.empty()?File():File(p,mode); }
    bool exists(const String& name) { auto p=resolve(name); std::error_code ec; return !p.empty() && std::filesystem::exists(p,ec); }
    bool remove(const String& name) { auto p=resolve(name); std::error_code ec; return !p.empty() && !std::filesystem::is_directory(p,ec) && std::filesystem::remove(p,ec); }
    bool rename(const String& from,const String& to) { auto p=resolve(from),q=resolve(to); if(p.empty() || q.empty()) return false; std::error_code ec; std::filesystem::rename(p,q,ec); return !ec; }
    bool mkdir(const String& name) { auto p=resolve(name); std::error_code ec; return !p.empty() && std::filesystem::create_directory(p,ec); }
    bool rmdir(const String& name) { auto p=resolve(name); std::error_code ec; return !p.empty() && p!=root && std::filesystem::is_directory(p,ec) && std::filesystem::remove(p,ec); }
};
}
