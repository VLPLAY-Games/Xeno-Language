// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0
#include "xeno_storage.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <vector>
#ifdef ARDUINO_ARCH_ESP32
#include <Preferences.h>
#include <esp_sleep.h>
#include <nvs.h>
#endif

struct XenoStorage::Impl {
    fs::FS* filesystem = nullptr;
    String root = "/";
    bool writable = false, nvs_enabled = false, nvs_writable = false, power_allowed = false;
    String nvs_name;
    struct Handle {
        File file;
        bool writable = false;
    };
    std::map<int32_t, Handle> files;
    int32_t next_handle = 1;
#ifdef ARDUINO_ARCH_ESP32
    Preferences preferences;
    bool preferences_open = false;
#else
    std::map<String, std::map<String, std::vector<uint8_t> > > preferences;
#endif
};
namespace {
bool keyValid(const String& key) {
    if (key.isEmpty() || key.length() > 15)
        return false;
    for (size_t i = 0; i < key.length(); ++i)
        if (!isalnum(static_cast<unsigned char>(key[i])) && key[i] != '_' && key[i] != '-')
            return false;
    return true;
}
bool path(const String& root, const String& relative, String& out) {
    if (relative.isEmpty() || relative.length() > 256)
        return false;
    std::vector<String> parts;
    int start = relative.startsWith("/") ? 1 : 0;
    while (start < relative.length()) {
        int end = relative.indexOf('/', start);
        if (end < 0)
            end = relative.length();
        String part = relative.substring(start, end);
        for (size_t i = 0; i < part.length(); ++i)
            if (static_cast<uint8_t>(part[i]) < 32 || part[i] == '\\')
                return false;
        if (part == "..") {
            if (parts.empty())
                return false;
            parts.pop_back();
        } else if (part != "." && !part.isEmpty())
            parts.push_back(part);
        start = end + 1;
    }
    out = root;
    if (out.endsWith("/") && out.length() > 1)
        out = out.substring(0, out.length() - 1);
    for (const auto& part : parts) {
        if (!out.endsWith("/"))
            out += '/';
        out += part;
    }
    return true;
}
bool encode(XenoNativeContext& c, const XenoValue& v, std::vector<uint8_t>& out, String& error) {
    out = {'X', 'N', 1, static_cast<uint8_t>(v.type)};
    uint64_t bits = 0;
    unsigned size = 0;
    switch (v.type) {
        case TYPE_NULL:
            return true;
        case TYPE_BOOL:
            bits = v.bool_val;
            size = 1;
            break;
        case TYPE_INT:
            bits = static_cast<uint32_t>(v.int_val);
            size = 4;
            break;
        case TYPE_INT64:
            std::memcpy(&bits, &v.int64_val, 8);
            size = 8;
            break;
        case TYPE_UINT64:
            bits = v.uint64_val;
            size = 8;
            break;
        case TYPE_FLOAT: {
            uint32_t f;
            std::memcpy(&f, &v.float_val, 4);
            bits = f;
            size = 4;
            break;
        }
        case TYPE_DOUBLE:
            std::memcpy(&bits, &v.double_val, 8);
            size = 8;
            break;
        case TYPE_STRING: {
            const auto& s = c.strings[v.string_index];
            if (s.length() > 4092) {
                error = "NVS value too large";
                return false;
            }
            for (size_t i = 0; i < s.length(); ++i)
                out.push_back(s[i]);
            return true;
        }
        case TYPE_BUFFER: {
            const auto& b = c.buffers[v.object_index];
            if (b.size() > 4092) {
                error = "NVS value too large";
                return false;
            }
            out.insert(out.end(), b.begin(), b.end());
            return true;
        }
        default:
            error = "NVS supports scalar, string and buffer values";
            return false;
    }
    for (unsigned i = 0; i < size; ++i)
        out.push_back((bits >> (i * 8)) & 255);
    return true;
}
bool decode(XenoNativeContext& c, const std::vector<uint8_t>& bytes, XenoValue& v, String& e) {
    if (bytes.size() < 4 || bytes[0] != 'X' || bytes[1] != 'N' || bytes[2] != 1) {
        e = "Corrupt or incompatible NVS value";
        return false;
    }
    auto type = static_cast<XenoDataType>(bytes[3]);
    size_t size = bytes.size() - 4;
    if (type == TYPE_STRING) {
        String s;
        for (size_t i = 4; i < bytes.size(); ++i)
            s += static_cast<char>(bytes[i]);
        v = c.make_string(s);
        return true;
    }
    if (type == TYPE_BUFFER) {
        v = c.make_buffer(size);
        if (v.type != TYPE_BUFFER)
            return false;
        std::copy(bytes.begin() + 4, bytes.end(), c.buffers[v.object_index].begin());
        return true;
    }
    size_t expected = type == TYPE_NULL ? 0 : type == TYPE_BOOL ? 1 : (type == TYPE_INT || type == TYPE_FLOAT) ? 4 : 8;
    if (size != expected || (type != TYPE_NULL && type != TYPE_BOOL && type != TYPE_INT && type != TYPE_FLOAT &&
                             type != TYPE_INT64 && type != TYPE_UINT64 && type != TYPE_DOUBLE)) {
        e = "Corrupt NVS type or length";
        return false;
    }
    uint64_t bits = 0;
    for (size_t i = 0; i < size; ++i)
        bits |= static_cast<uint64_t>(bytes[i + 4]) << (i * 8);
    v = XenoValue::makeNull();
    v.type = type;
    if (type == TYPE_BOOL) {
        if (bits > 1) {
            e = "Invalid bool";
            return false;
        }
        v.bool_val = bits != 0;
    }
    if (type == TYPE_INT) {
        uint32_t n = bits;
        std::memcpy(&v.int_val, &n, 4);
    }
    if (type == TYPE_FLOAT) {
        uint32_t n = bits;
        std::memcpy(&v.float_val, &n, 4);
    }
    if (type == TYPE_INT64)
        std::memcpy(&v.int64_val, &bits, 8);
    if (type == TYPE_DOUBLE)
        std::memcpy(&v.double_val, &bits, 8);
    if (type == TYPE_UINT64)
        v.uint64_val = bits;
    return true;
}
}  // namespace
XenoStorage::XenoStorage() : impl(new Impl()) {}
XenoStorage::~XenoStorage() {
    reset();
}
bool XenoStorage::configureFiles(fs::FS* filesystem, const String& root, bool writable) {
    String normalized;
    if (!root.startsWith("/") || !path("/", root, normalized))
        return false;
    reset();
    impl->filesystem = filesystem;
    impl->root = normalized;
    impl->writable = writable;
    return true;
}
bool XenoStorage::configureNVS(const String& name, bool writable) {
    if (!keyValid(name))
        return false;
    reset();
    impl->nvs_name = name;
    impl->nvs_enabled = true;
    impl->nvs_writable = writable;
    return true;
}
void XenoStorage::allowPower(bool allowed) {
    impl->power_allowed = allowed;
}
void XenoStorage::reset() {
    for (auto& h : impl->files)
        h.second.file.close();
    impl->files.clear();
#ifdef ARDUINO_ARCH_ESP32
    if (impl->preferences_open)
        impl->preferences.end();
    impl->preferences_open = false;
#endif
}
size_t XenoStorage::memoryUsage() const {
    size_t size = sizeof(*this) + sizeof(Impl) + impl->files.size() * 1024;
#ifndef ARDUINO_ARCH_ESP32
    for (const auto& space : impl->preferences)
        for (const auto& entry : space.second)
            size += 256 + entry.second.capacity();
#endif
    return size;
}
bool XenoStorage::call(const String& module, const String& op, XenoNativeContext& c, const std::vector<XenoValue>& a,
                       XenoValue& r, String& e) {
    auto text = [&](size_t i) { return c.strings[a[i].string_index]; };
    auto bad = [&](const char* reason) {
        e = reason;
        return false;
    };
    r = XenoValue::makeNull();
    if (module == "power") {
        if (op != "wakeupCause" && !impl->power_allowed)
            return bad("Power operations are disabled by the firmware");
#ifdef ARDUINO_ARCH_ESP32
        if (op == "wakeupCause") {
            r = XenoValue::makeInt(esp_sleep_get_wakeup_cause());
            return true;
        }
        uint64_t us = a[0].uint64_val;
        if (!us || us > 7ULL * 86400 * 1000000)
            return bad("Sleep duration must be 1 us..7 days");
        if (esp_sleep_enable_timer_wakeup(us) != ESP_OK)
            return bad("Timer wakeup configuration failed");
        if (op == "deep") {
            reset();
            esp_deep_sleep_start();
            return bad("Deep sleep unexpectedly returned");
        }
        esp_err_t status = esp_light_sleep_start();
        esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
        if (status != ESP_OK)
            return bad("Light sleep rejected by platform");
        r = XenoValue::makeInt(esp_sleep_get_wakeup_cause());
        return true;
#else
        return bad("Physical sleep is unavailable on the host");
#endif
    }
    if (module == "nvs") {
        if (!impl->nvs_enabled)
            return bad("NVS is not configured");
        if ((op == "set" || op == "remove" || op == "clear") && !impl->nvs_writable)
            return bad("NVS is read-only");
        String key = op == "clear" ? String() : text(0);
        if (op != "clear" && !keyValid(key))
            return bad("Invalid NVS key");
#ifdef ARDUINO_ARCH_ESP32
        if (!impl->preferences_open) {
            impl->preferences_open = impl->preferences.begin(impl->nvs_name.c_str(), !impl->nvs_writable);
            if (!impl->preferences_open) {
                nvs_handle_t handle;
                esp_err_t status = nvs_open(impl->nvs_name.c_str(), NVS_READONLY, &handle);
                if (status == ESP_OK)
                    nvs_close(handle);
                if (!impl->nvs_writable && status == ESP_ERR_NVS_NOT_FOUND) {
                    if (op == "get") {
                        r = a[1];
                        return true;
                    }
                    if (op == "has") {
                        r = XenoValue::makeBool(false);
                        return true;
                    }
                }
                return bad("NVS namespace cannot be opened");
            }
        }
        auto& store = impl->preferences;
        bool exists = op == "clear" ? false : store.isKey(key.c_str());
#else
        auto& store = impl->preferences[impl->nvs_name];
        bool exists = store.count(key) != 0;
#endif
        if (op == "has") {
            r = XenoValue::makeBool(exists);
            return true;
        }
        if (op == "clear") {
#ifdef ARDUINO_ARCH_ESP32
            if (!store.clear())
                return bad("NVS clear failed");
#else
            store.clear();
#endif
            return true;
        }
        if (op == "remove") {
#ifdef ARDUINO_ARCH_ESP32
            r = XenoValue::makeBool(exists && store.remove(key.c_str()));
#else
            r = XenoValue::makeBool(store.erase(key));
#endif
            return true;
        }
        if (op == "get" && !exists) {
            r = a[1];
            return true;
        }
        if (!c.reserve_memory(16384))
            return false;
        std::vector<uint8_t> data;
        if (op == "set") {
            if (!encode(c, a[1], data, e))
                return false;
#ifdef ARDUINO_ARCH_ESP32
            if (store.putBytes(key.c_str(), data.data(), data.size()) != data.size())
                return bad("NVS write failed");
#else
            store[key] = data;
#endif
            return true;
        }
#ifdef ARDUINO_ARCH_ESP32
        size_t length = store.getBytesLength(key.c_str());
        if (length < 4 || length > 4096)
            return bad("Invalid NVS value size");
        data.resize(length);
        if (store.getBytes(key.c_str(), data.data(), length) != length)
            return bad("NVS read failed");
#else
        data = store[key];
#endif
        return decode(c, data, r, e);
    }
    if (module != "files" || !impl->filesystem)
        return bad("Filesystem is not configured");
    auto& fs = *impl->filesystem;
    if (op == "open" || op == "exists" || op == "remove" || op == "rename" || op == "mkdir" || op == "rmdir" || op == "list") {
        String name;
        if (!path(impl->root, text(0), name))
            return bad("Invalid or escaping path");
        if (op == "exists") {
            r = XenoValue::makeBool(fs.exists(name));
            return true;
        }
        if (op == "list") {
            File dir = fs.open(name, "r");
            if (!dir || !dir.isDirectory())
                return bad("Directory cannot be opened");
            std::vector<String> names;
            while (true) {
                File file = dir.openNextFile();
                if (!file)
                    break;
                if (names.size() >= 256 || !c.reserve_memory(512 + names.size() * 256)) {
                    file.close();
                    dir.close();
                    return bad("Directory listing exceeds budget");
                }
                names.push_back(file.name());
                file.close();
            }
            dir.close();
            r = c.make_array(names.size());
            if (r.type != TYPE_ARRAY)
                return false;
            for (size_t i = 0; i < names.size(); ++i)
                c.arrays[r.array_index][i] = c.make_string(names[i]);
            return true;
        }
        if (op == "open") {
            String mode = text(1);
            if (mode != "r" && mode != "w" && mode != "a")
                return bad("File mode must be r, w or a");
            if (mode != "r" && !impl->writable)
                return bad("Filesystem is read-only");
            if (impl->files.size() >= 16 || impl->next_handle == INT32_MAX || !c.reserve_memory(2048))
                return bad("File handle budget exceeded");
            File file = fs.open(name, mode.c_str());
            if (!file || file.isDirectory()) {
                file.close();
                return bad("File cannot be opened");
            }
            int32_t id = impl->next_handle++;
            impl->files[id].file = file;
            impl->files[id].writable = mode != "r";
            r = XenoValue::makeInt(id);
            return true;
        }
        if (!impl->writable)
            return bad("Filesystem is read-only");
        if (op == "remove")
            r = XenoValue::makeBool(fs.remove(name));
        else if (op == "mkdir")
            r = XenoValue::makeBool(fs.mkdir(name));
        else if (op == "rmdir")
            r = XenoValue::makeBool(fs.rmdir(name));
        else {
            String target;
            if (!path(impl->root, text(1), target))
                return bad("Invalid rename target");
            r = XenoValue::makeBool(fs.rename(name, target));
        }
        return true;
    }
    auto found = impl->files.find(a[0].int_val);
    if (found == impl->files.end())
        return bad("Invalid or closed file handle");
    auto& file = found->second.file;
    if (op == "close") {
        file.close();
        impl->files.erase(found);
        return true;
    }
    if (op == "size") {
        r = XenoValue::makeUInt64(file.size());
        return true;
    }
    if (op == "position") {
        r = XenoValue::makeUInt64(file.position());
        return true;
    }
    if (op == "seek") {
        if (a[1].uint64_val > UINT32_MAX || !file.seek(static_cast<uint32_t>(a[1].uint64_val)))
            return bad("File seek failed");
        return true;
    }
    if (op == "flush") {
        file.flush();
        return true;
    }
    if (op == "read") {
        int count = a[1].int_val;
        if (count < 0 || count > 4096)
            return bad("File read count must be 0..4096");
        size_t remaining = file.position() >= file.size() ? 0 : file.size() - file.position();
        size_t wanted = std::min(static_cast<size_t>(count), remaining);
        r = c.make_buffer(wanted);
        if (r.type != TYPE_BUFFER)
            return false;
        size_t actual = file.read(c.buffers[r.object_index].data(), wanted);
        if (actual > wanted)
            return bad("Invalid filesystem read result");
        c.buffers[r.object_index].resize(actual);
        return true;
    }
    if (!found->second.writable)
        return bad("File handle is read-only");
    const auto& data = c.buffers[a[1].object_index];
    if (data.size() > 4096)
        return bad("Writes are limited to 4096 bytes per call");
    size_t written = file.write(data.data(), data.size());
    if (written != data.size())
        return bad("Short file write");
    r = XenoValue::makeInt(written);
    return true;
}
