// ZenClient - small JSON reader/writer shared by configs, themes and the launcher.
#pragma once
#include <string>
#include <vector>
#include <utility>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

inline void JStr(std::string& o, const std::string& s) {
    o += '"';
    for (unsigned char c : s) {
        switch (c) {
        case '"': o += "\\\""; break;
        case '\\': o += "\\\\"; break;
        case '\n': o += "\\n"; break;
        case '\r': o += "\\r"; break;
        case '\t': o += "\\t"; break;
        default:
            if (c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; }
            else o += (char)c;
        }
    }
    o += '"';
}

struct JVal {
    enum T { Null, Bool, Num, Str, Obj, Arr } t = Null;
    bool b = false;
    double n = 0;
    std::string s;
    std::vector<std::pair<std::string, JVal>> o;
    std::vector<JVal> a;
    const JVal* Get(const char* k) const {
        for (auto& kv : o) if (kv.first == k) return &kv.second;
        return nullptr;
    }
};

struct JParser {
    const char* p;
    const char* end;
    std::string err;
    void Ws() { while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) ++p; }
    bool Fail(const char* m) { if (err.empty()) err = m; return false; }
    static void PutUtf8(std::string& o, unsigned cp) {
        if (cp < 0x80) o += (char)cp;
        else if (cp < 0x800) { o += (char)(0xC0 | (cp >> 6)); o += (char)(0x80 | (cp & 0x3F)); }
        else if (cp < 0x10000) { o += (char)(0xE0 | (cp >> 12)); o += (char)(0x80 | ((cp >> 6) & 0x3F)); o += (char)(0x80 | (cp & 0x3F)); }
        else { o += (char)(0xF0 | (cp >> 18)); o += (char)(0x80 | ((cp >> 12) & 0x3F)); o += (char)(0x80 | ((cp >> 6) & 0x3F)); o += (char)(0x80 | (cp & 0x3F)); }
    }
    bool Hex4(unsigned& v) {
        if (end - p < 4) return false;
        v = 0;
        for (int i = 0; i < 4; ++i, ++p) {
            char c = *p; v <<= 4;
            if (c >= '0' && c <= '9') v |= c - '0'; else if (c >= 'a' && c <= 'f') v |= c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') v |= c - 'A' + 10; else return false;
        }
        return true;
    }
    bool String(std::string& out) {
        if (p >= end || *p != '"') return Fail("ожидалась строка");
        ++p;
        while (p < end && *p != '"') {
            if (*p == '\\') {
                if (++p >= end) break;
                char c = *p++;
                switch (c) {
                case 'n': out += '\n'; break; case 'r': out += '\r'; break; case 't': out += '\t'; break;
                case 'b': out += '\b'; break; case 'f': out += '\f'; break;
                case 'u': {
                    unsigned cp;
                    if (!Hex4(cp)) return Fail("неверный \\u");
                    if (cp >= 0xD800 && cp < 0xDC00 && end - p >= 6 && p[0] == '\\' && p[1] == 'u') {
                        p += 2; unsigned lo;
                        if (!Hex4(lo)) return Fail("неверный \\u");
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    }
                    PutUtf8(out, cp);
                    break;
                }
                default: out += c;
                }
            } else out += *p++;
        }
        if (p >= end) return Fail("незакрытая строка");
        ++p;
        return true;
    }
    bool Value(JVal& v, int depth = 0) {
        if (depth > 32) return Fail("слишком глубокая вложенность");
        Ws();
        if (p >= end) return Fail("неожиданный конец файла");
        char c = *p;
        if (c == '{') {
            v.t = JVal::Obj; ++p; Ws();
            if (p < end && *p == '}') { ++p; return true; }
            for (;;) {
                Ws();
                std::string k;
                if (!String(k)) return false;
                Ws();
                if (p >= end || *p != ':') return Fail("ожидалось ':'");
                ++p;
                JVal child;
                if (!Value(child, depth + 1)) return false;
                v.o.emplace_back(std::move(k), std::move(child));
                Ws();
                if (p < end && *p == ',') { ++p; continue; }
                if (p < end && *p == '}') { ++p; return true; }
                return Fail("ожидалось ',' или '}'");
            }
        }
        if (c == '[') {
            v.t = JVal::Arr; ++p; Ws();
            if (p < end && *p == ']') { ++p; return true; }
            for (;;) {
                JVal child;
                if (!Value(child, depth + 1)) return false;
                v.a.push_back(std::move(child));
                Ws();
                if (p < end && *p == ',') { ++p; continue; }
                if (p < end && *p == ']') { ++p; return true; }
                return Fail("ожидалось ',' или ']'");
            }
        }
        if (c == '"') { v.t = JVal::Str; return String(v.s); }
        if (!strncmp(p, "true", 4) && end - p >= 4) { v.t = JVal::Bool; v.b = true; p += 4; return true; }
        if (!strncmp(p, "false", 5) && end - p >= 5) { v.t = JVal::Bool; v.b = false; p += 5; return true; }
        if (!strncmp(p, "null", 4) && end - p >= 4) { v.t = JVal::Null; p += 4; return true; }
        if (c == '-' || (c >= '0' && c <= '9')) {
            char* e = nullptr;
            std::string tmp(p, std::min<size_t>(end - p, 64));
            v.n = strtod(tmp.c_str(), &e);
            if (e == tmp.c_str()) return Fail("неверное число");
            v.t = JVal::Num;
            p += e - tmp.c_str();
            return true;
        }
        return Fail("неизвестное значение");
    }
};
