// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
#include <cstring>
#include <vector>

#include "../runtime/xeno_types.h"
#include "xeno_library.h"

namespace {
using Callback = std::function<bool(XenoNativeContext&, const std::vector<XenoValue>&, XenoValue&, String&)>;
void add(XenoLibrary& library, const char* name, std::vector<XenoDataType> args, XenoDataType type, Callback callback) {
    XenoNativeFunction f;
    f.name = library.name + "." + name;
    f.parameters = args;
    f.result_type = type;
    f.invoke = callback;
    library.functions.push_back(f);
}
String text(XenoNativeContext& c, const XenoValue& v) {
    return c.strings[v.string_index];
}
bool utf8(const String& s, std::vector<size_t>& offsets) {
    offsets.clear();
    for (size_t i = 0; i < s.length();) {
        offsets.push_back(i);
        uint8_t c = s[i];
        size_t count = 0;
        uint32_t cp = 0;
        if (c < 0x80) {
            ++i;
            continue;
        }
        if ((c & 0xE0) == 0xC0) {
            count = 2;
            cp = c & 31;
        } else if ((c & 0xF0) == 0xE0) {
            count = 3;
            cp = c & 15;
        } else if ((c & 0xF8) == 0xF0) {
            count = 4;
            cp = c & 7;
        } else
            return false;
        if (i + count > s.length())
            return false;
        for (size_t j = 1; j < count; ++j) {
            uint8_t next = s[i + j];
            if ((next & 0xC0) != 0x80)
                return false;
            cp = (cp << 6) | (next & 63);
        }
        if ((count == 2 && cp < 0x80) || (count == 3 && cp < 0x800) || (count == 4 && cp < 0x10000) || cp > 0x10ffff ||
            (cp >= 0xd800 && cp <= 0xdfff))
            return false;
        i += count;
    }
    offsets.push_back(s.length());
    return true;
}
String scalar(XenoNativeContext& c, const XenoValue& v) {
    if (v.type == TYPE_STRING)
        return text(c, v);
    if (xenoNumeric(v.type))
        return xenoNumberString(v);
    if (v.type == TYPE_BOOL)
        return v.bool_val ? "true" : "false";
    if (v.type == TYPE_NULL)
        return "null";
    return String("[") + xenoTypeName(v.type) + "]";
}
}  // namespace
XenoLibrary xenoTypesLibrary() {
    XenoLibrary lib;
    lib.name = "types";
    for (auto target : {TYPE_INT, TYPE_INT64, TYPE_UINT64, TYPE_FLOAT, TYPE_DOUBLE}) {
        add(lib, xenoTypeName(target), {TYPE_ANY}, target,
            [target](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String& e) {
                XenoValue value = a[0];
                if (value.type == TYPE_STRING) {
                    String s = text(c, value);
                    String suffix = (target == TYPE_UINT64 ? "u64" : target == TYPE_INT || target == TYPE_INT64 ? "i64" : "f64");
                    if (!xenoParseNumber(s + suffix, value)) {
                        e = "Invalid numeric string";
                        return false;
                    }
                }
                return xenoCast(value, target, r, e);
            });
    }
    add(lib, "string", {TYPE_ANY}, TYPE_STRING, [](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String&) {
        r = c.make_string(scalar(c, a[0]));
        return true;
    });
    add(lib, "name", {TYPE_ANY}, TYPE_STRING, [](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String&) {
        r = c.make_string(xenoTypeName(a[0].type));
        return true;
    });
    return lib;
}
XenoLibrary xenoBytesLibrary() {
    XenoLibrary lib;
    lib.name = "bytes";
    add(lib, "new", {TYPE_INT}, TYPE_BUFFER, [](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String& e) {
        if (a[0].int_val < 0) {
            e = "Negative buffer size";
            return false;
        }
        r = c.make_buffer(a[0].int_val);
        return r.type == TYPE_BUFFER;
    });
    add(lib, "len", {TYPE_BUFFER}, TYPE_INT, [](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String&) {
        r = XenoValue::makeInt(c.buffers[a[0].object_index].size());
        return true;
    });
    add(lib, "get", {TYPE_BUFFER, TYPE_INT}, TYPE_INT,
        [](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String& e) {
            auto& b = c.buffers[a[0].object_index];
            int i = a[1].int_val;
            if (i < 0 || static_cast<size_t>(i) >= b.size()) {
                e = "Buffer index out of bounds";
                return false;
            }
            r = XenoValue::makeInt(b[i]);
            return true;
        });
    add(lib, "set", {TYPE_BUFFER, TYPE_INT, TYPE_INT}, TYPE_NULL,
        [](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String& e) {
            auto& b = c.buffers[a[0].object_index];
            int i = a[1].int_val, v = a[2].int_val;
            if (i < 0 || static_cast<size_t>(i) >= b.size() || v < 0 || v > 255) {
                e = "Invalid buffer index or byte";
                return false;
            }
            b[i] = v;
            r = XenoValue::makeNull();
            return true;
        });
    add(lib, "fill", {TYPE_BUFFER, TYPE_INT}, TYPE_NULL,
        [](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String& e) {
            int v = a[1].int_val;
            if (v < 0 || v > 255) {
                e = "Invalid byte";
                return false;
            }
            auto& b = c.buffers[a[0].object_index];
            std::fill(b.begin(), b.end(), v);
            r = XenoValue::makeNull();
            return true;
        });
    add(lib, "slice", {TYPE_BUFFER, TYPE_INT, TYPE_INT}, TYPE_BUFFER,
        [](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String& e) {
            size_t index = a[0].object_index;
            int start = a[1].int_val, count = a[2].int_val;
            if (start < 0 || count < 0 || static_cast<size_t>(start) > c.buffers[index].size() ||
                static_cast<size_t>(count) > c.buffers[index].size() - start) {
                e = "Invalid buffer slice";
                return false;
            }
            r = c.make_buffer(count);
            if (r.type != TYPE_BUFFER)
                return false;
            std::copy(c.buffers[index].begin() + start, c.buffers[index].begin() + start + count,
                      c.buffers[r.object_index].begin());
            return true;
        });
    add(lib, "copy", {TYPE_BUFFER, TYPE_INT, TYPE_BUFFER, TYPE_INT, TYPE_INT}, TYPE_NULL,
        [](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String& e) {
            auto& dst = c.buffers[a[0].object_index];
            auto& src = c.buffers[a[2].object_index];
            int d = a[1].int_val, s = a[3].int_val, n = a[4].int_val;
            if (d < 0 || s < 0 || n < 0 || static_cast<size_t>(d) > dst.size() || static_cast<size_t>(s) > src.size() ||
                static_cast<size_t>(n) > dst.size() - d || static_cast<size_t>(n) > src.size() - s) {
                e = "Buffer copy out of bounds";
                return false;
            }
            if (n)
                std::memmove(dst.data() + d, src.data() + s, n);
            r = XenoValue::makeNull();
            return true;
        });
    add(lib, "fromString", {TYPE_STRING}, TYPE_BUFFER,
        [](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String&) {
            String s = text(c, a[0]);
            r = c.make_buffer(s.length());
            if (r.type != TYPE_BUFFER)
                return false;
            for (size_t i = 0; i < s.length(); ++i)
                c.buffers[r.object_index][i] = s[i];
            return true;
        });
    add(lib, "toString", {TYPE_BUFFER}, TYPE_STRING,
        [](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String& e) {
            const auto& b = c.buffers[a[0].object_index];
            if (b.size() > c.max_string_length) {
                e = "String length limit exceeded";
                return false;
            }
            if (!c.reserve_memory(b.size() * (sizeof(size_t) * 2 + 4) + 128))
                return false;
            String s;
            s.reserve(b.size());
            for (uint8_t v : b)
                s += static_cast<char>(v);
            std::vector<size_t> positions;
            if (!utf8(s, positions)) {
                e = "Invalid UTF-8";
                return false;
            }
            r = c.make_string(s);
            return true;
        });
    for (auto type : {TYPE_INT64, TYPE_UINT64, TYPE_DOUBLE}) {
        const char* read = type == TYPE_INT64 ? "readI64" : type == TYPE_UINT64 ? "readU64" : "readF64";
        const char* write = type == TYPE_INT64 ? "writeI64" : type == TYPE_UINT64 ? "writeU64" : "writeF64";
        add(lib, read, {TYPE_BUFFER, TYPE_INT}, type,
            [type](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String& e) {
                auto& b = c.buffers[a[0].object_index];
                int offset = a[1].int_val;
                if (offset < 0 || static_cast<size_t>(offset) > b.size() || b.size() - offset < 8) {
                    e = "Buffer read out of bounds";
                    return false;
                }
                uint64_t bits = 0;
                for (unsigned i = 0; i < 8; ++i)
                    bits |= static_cast<uint64_t>(b[offset + i]) << (i * 8);
                r = XenoValue::makeUInt64(bits);
                if (type == TYPE_INT64) {
                    r.type = TYPE_INT64;
                    std::memcpy(&r.int64_val, &bits, 8);
                }
                if (type == TYPE_DOUBLE) {
                    r.type = TYPE_DOUBLE;
                    std::memcpy(&r.double_val, &bits, 8);
                }
                return true;
            });
        add(lib, write, {TYPE_BUFFER, TYPE_INT, type}, TYPE_NULL,
            [type](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String& e) {
                auto& b = c.buffers[a[0].object_index];
                int offset = a[1].int_val;
                if (offset < 0 || static_cast<size_t>(offset) > b.size() || b.size() - offset < 8) {
                    e = "Buffer write out of bounds";
                    return false;
                }
                XenoValue v;
                if (!xenoCast(a[2], type, v, e))
                    return false;
                uint64_t bits = 0;
                if (type == TYPE_INT64)
                    std::memcpy(&bits, &v.int64_val, 8);
                else if (type == TYPE_DOUBLE)
                    std::memcpy(&bits, &v.double_val, 8);
                else
                    bits = v.uint64_val;
                for (unsigned i = 0; i < 8; ++i)
                    b[offset + i] = (bits >> (i * 8)) & 255;
                r = XenoValue::makeNull();
                return true;
            });
    }
    return lib;
}
XenoLibrary xenoRecordsLibrary() {
    XenoLibrary lib;
    lib.name = "records";
    add(lib, "new", {}, TYPE_OBJECT, [](XenoNativeContext& c, const std::vector<XenoValue>&, XenoValue& r, String&) {
        r = c.make_record();
        return r.type == TYPE_OBJECT;
    });
    add(lib, "typed", {TYPE_STRING, TYPE_STRING}, TYPE_OBJECT,
        [](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String& e) {
            String name = text(c, a[0]), spec = text(c, a[1]);
            r = c.make_record();
            if (r.type != TYPE_OBJECT)
                return false;
            c.records[r.object_index].name = name;
            c.records[r.object_index].sealed = true;
            int start = 0;
            while (start < spec.length()) {
                int end = spec.indexOf(',', start);
                if (end < 0)
                    end = spec.length();
                String field = spec.substring(start, end);
                int colon = field.indexOf(':');
                String key = field.substring(0, colon);
                key.trim();
                String type_name = field.substring(colon + 1);
                type_name.trim();
                XenoDataType type;
                if (colon <= 0 || key.isEmpty() || key.length() > 64 || !xenoParseType(type_name, type) || type == TYPE_VOID ||
                    !c.reserve_memory(512 + key.length() * 4)) {
                    e = "Invalid record schema";
                    return false;
                }
                auto& record = c.records[r.object_index];
                if (record.fields.size() >= 128 || record.fields.count(key)) {
                    e = "Duplicate or excessive record fields";
                    return false;
                }
                record.constraints[key] = type;
                record.fields[key] = XenoValue::makeNull();
                start = end + 1;
            }
            return true;
        });
    add(lib, "get", {TYPE_OBJECT, TYPE_STRING}, TYPE_ANY,
        [](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String& e) {
            auto& fields = c.records[a[0].object_index].fields;
            auto it = fields.find(text(c, a[1]));
            if (it == fields.end()) {
                e = "Record field not found";
                return false;
            }
            r = it->second;
            return true;
        });
    add(lib, "has", {TYPE_OBJECT, TYPE_STRING}, TYPE_BOOL,
        [](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String&) {
            r = XenoValue::makeBool(c.records[a[0].object_index].fields.count(text(c, a[1])));
            return true;
        });
    add(lib, "set", {TYPE_OBJECT, TYPE_STRING, TYPE_ANY}, TYPE_NULL,
        [](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String& e) {
            String key = text(c, a[1]);
            if (key.isEmpty() || key.length() > 64 || !c.reserve_memory(512 + key.length() * 4)) {
                e = "Invalid record key";
                return false;
            }
            auto& record = c.records[a[0].object_index];
            auto it = record.constraints.find(key);
            XenoValue v = a[2];
            if (record.sealed && it == record.constraints.end()) {
                e = "Unknown typed field";
                return false;
            }
            if (it != record.constraints.end() && v.type != TYPE_NULL) {
                XenoValue converted;
                if (!xenoMatchesType(it->second, v.type) || !xenoCast(v, it->second, converted, e)) {
                    e = "Record field type mismatch";
                    return false;
                }
                v = converted;
            }
            if (record.fields.size() >= 128 && !record.fields.count(key)) {
                e = "Record capacity exceeded";
                return false;
            }
            record.fields[key] = v;
            r = XenoValue::makeNull();
            return true;
        });
    return lib;
}
XenoLibrary xenoStringsLibrary() {
    XenoLibrary lib;
    lib.name = "strings";
    add(lib, "length", {TYPE_STRING}, TYPE_INT,
        [](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String& e) {
            if (!c.reserve_memory(c.strings[a[0].string_index].length() * sizeof(size_t) * 2 + 128))
                return false;
            std::vector<size_t> p;
            if (!utf8(text(c, a[0]), p)) {
                e = "Invalid UTF-8";
                return false;
            }
            r = XenoValue::makeInt(p.size() - 1);
            return true;
        });
    add(lib, "bytes", {TYPE_STRING}, TYPE_INT, [](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String&) {
        r = XenoValue::makeInt(text(c, a[0]).length());
        return true;
    });
    add(lib, "slice", {TYPE_STRING, TYPE_INT, TYPE_INT}, TYPE_STRING,
        [](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String& e) {
            String s = text(c, a[0]);
            if (!c.reserve_memory(s.length() * sizeof(size_t) * 2 + 128))
                return false;
            std::vector<size_t> p;
            int start = a[1].int_val, count = a[2].int_val;
            if (!utf8(s, p) || start < 0 || count < 0 || static_cast<size_t>(start) >= p.size() ||
                static_cast<size_t>(count) > p.size() - 1 - start) {
                e = "Invalid UTF-8 slice";
                return false;
            }
            r = c.make_string(s.substring(p[start], p[start + count]));
            return true;
        });
    add(lib, "find", {TYPE_STRING, TYPE_STRING, TYPE_INT}, TYPE_INT,
        [](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String& e) {
            String s = text(c, a[0]), needle = text(c, a[1]);
            if (!c.reserve_memory((s.length() + needle.length()) * sizeof(size_t) * 2 + 128))
                return false;
            std::vector<size_t> p, q;
            int start = a[2].int_val;
            if (!utf8(s, p) || !utf8(needle, q) || start < 0 || static_cast<size_t>(start) >= p.size()) {
                e = "Invalid UTF-8 search";
                return false;
            }
            int found = s.indexOf(needle, p[start]);
            int index = -1;
            if (found >= 0)
                index = std::lower_bound(p.begin(), p.end(), static_cast<size_t>(found)) - p.begin();
            r = XenoValue::makeInt(index);
            return true;
        });
    for (const char* operation : {"trim", "upperAscii", "lowerAscii"}) {
        String op(operation);
        add(lib, operation, {TYPE_STRING}, TYPE_STRING,
            [op](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String&) {
                String s = text(c, a[0]);
                if (op == "trim")
                    s.trim();
                else
                    for (size_t i = 0; i < s.length(); ++i) {
                        char ch = s[i];
                        if (op == "upperAscii" && ch >= 'a' && ch <= 'z')
                            s[i] = ch - 'a' + 'A';
                        if (op == "lowerAscii" && ch >= 'A' && ch <= 'Z')
                            s[i] = ch - 'A' + 'a';
                    }
                r = c.make_string(s);
                return true;
            });
    }
    add(lib, "replace", {TYPE_STRING, TYPE_STRING, TYPE_STRING}, TYPE_STRING,
        [](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String& e) {
            String s = text(c, a[0]), from = text(c, a[1]), to = text(c, a[2]), out;
            if (from.isEmpty()) {
                e = "Empty replacement pattern";
                return false;
            }
            for (size_t i = 0; i < s.length();) {
                if (s.substring(i, i + from.length()) == from) {
                    if (!c.reserve_memory(to.length() * 4 + out.length() * 4 + 128))
                        return false;
                    if (out.length() + to.length() > c.max_string_length) {
                        e = "Replacement exceeds string limit";
                        return false;
                    }
                    out += to;
                    i += from.length();
                } else {
                    if (out.length() >= c.max_string_length) {
                        e = "Replacement exceeds string limit";
                        return false;
                    }
                    out += s[i++];
                }
            }
            r = c.make_string(out);
            return true;
        });
    add(lib, "split", {TYPE_STRING, TYPE_STRING}, TYPE_ARRAY,
        [](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String& e) {
            String s = text(c, a[0]), delimiter = text(c, a[1]);
            if (delimiter.isEmpty()) {
                e = "Empty delimiter";
                return false;
            }
            std::vector<String> parts;
            int start = 0;
            while (true) {
                int end = s.indexOf(delimiter, start);
                if (end < 0)
                    end = s.length();
                if (!c.reserve_memory((parts.size() + 1) * 128 + s.length() * 4))
                    return false;
                parts.push_back(s.substring(start, end));
                if (parts.size() > 1024) {
                    e = "Too many split parts";
                    return false;
                }
                if (end == s.length())
                    break;
                start = end + delimiter.length();
            }
            if (!c.reserve_memory(parts.size() * sizeof(String) * 2 + s.length() * 4))
                return false;
            r = c.make_array(parts.size());
            if (r.type != TYPE_ARRAY)
                return false;
            for (size_t i = 0; i < parts.size(); ++i) {
                XenoValue value = c.make_string(parts[i]);
                c.arrays[r.array_index][i] = value;
            }
            return true;
        });
    add(lib, "join", {TYPE_ARRAY, TYPE_STRING}, TYPE_STRING,
        [](XenoNativeContext& c, const std::vector<XenoValue>& a, XenoValue& r, String& e) {
            String delimiter = text(c, a[1]), out;
            auto& array = c.arrays[a[0].array_index];
            for (size_t i = 0; i < array.size(); ++i) {
                if (array[i].type != TYPE_STRING) {
                    e = "join requires string elements";
                    return false;
                }
                String part = text(c, array[i]);
                if (!c.reserve_memory((out.length() + part.length() + delimiter.length()) * 4 + 128))
                    return false;
                if (out.length() + part.length() + (i ? delimiter.length() : 0) > c.max_string_length) {
                    e = "join exceeds string limit";
                    return false;
                }
                if (i)
                    out += delimiter;
                out += part;
            }
            r = c.make_string(out);
            return true;
        });
    return lib;
}
