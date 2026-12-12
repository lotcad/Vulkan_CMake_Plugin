// 아주 작은 JSON 읽기·쓰기 — 후보지 목록(site_candidates.json)과 딱지 글만 다룬다.
// 플러그인은 엔진 헤더 둘만 쓰기로 해서 nlohmann 을 들이지 않았다.
#pragma once

#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <algorithm>
#include <string>
#include <vector>

namespace mj {

struct Value {
    enum Kind { Null, Bool, Number, String, Array, Object } kind = Null;
    bool b = false;
    double n = 0;
    std::string s;
    std::vector<Value> a;
    std::vector<std::pair<std::string, Value>> o;   // 쓴 차례 그대로

    const Value* get(const std::string& k) const {
        for (const auto& kv : o) if (kv.first == k) return &kv.second;
        return nullptr;
    }
    std::string str(const std::string& k, const std::string& def = {}) const {
        const Value* v = get(k);
        return v && v->kind == String ? v->s : def;
    }
    double num(const std::string& k, double def = 0) const {
        const Value* v = get(k);
        return v && v->kind == Number ? v->n : def;
    }
    const std::vector<Value>& arr(const std::string& k) const {
        static const std::vector<Value> empty;
        const Value* v = get(k);
        return v && v->kind == Array ? v->a : empty;
    }
    void erase(const std::string& k) {
        o.erase(std::remove_if(o.begin(), o.end(), [&](const std::pair<std::string, Value>& e) { return e.first == k; }), o.end());
    }
    Value& set(const std::string& k, Value v) {
        for (auto& kv : o) if (kv.first == k) { kv.second = std::move(v); return kv.second; }
        o.emplace_back(k, std::move(v));
        return o.back().second;
    }
    static Value of(double x) { Value v; v.kind = Number; v.n = x; return v; }
    static Value of(const std::string& x) { Value v; v.kind = String; v.s = x; return v; }
    static Value of(const char* x) { return of(std::string(x)); }
    static Value flag(bool x) { Value v; v.kind = Bool; v.b = x; return v; }   // of(bool) 는 of(int→double) 와 헷갈려 이름을 따로
    static Value array() { Value v; v.kind = Array; return v; }
    static Value object() { Value v; v.kind = Object; return v; }
};

namespace detail {
    struct Parser {
        const std::string& t;
        std::size_t p = 0;
        bool ok = true;
        void ws() { while (p < t.size() && (t[p] == ' ' || t[p] == '\n' || t[p] == '\r' || t[p] == '\t')) ++p; }
        bool eat(char c) { ws(); if (p < t.size() && t[p] == c) { ++p; return true; } return false; }
        static void putUtf8(std::string& out, unsigned cp) {
            if (cp < 0x80) out += static_cast<char>(cp);
            else if (cp < 0x800) { out += static_cast<char>(0xC0 | (cp >> 6)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
            else if (cp < 0x10000) { out += static_cast<char>(0xE0 | (cp >> 12)); out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
            else { out += static_cast<char>(0xF0 | (cp >> 18)); out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F)); out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
        }
        std::string string() {
            std::string out;
            if (!eat('"')) { ok = false; return out; }
            while (p < t.size() && t[p] != '"') {
                char c = t[p++];
                if (c != '\\') { out += c; continue; }
                if (p >= t.size()) break;
                c = t[p++];
                switch (c) {
                    case 'n': out += '\n'; break;
                    case 't': out += '\t'; break;
                    case 'r': out += '\r'; break;
                    case 'b': out += '\b'; break;
                    case 'f': out += '\f'; break;
                    case 'u': {
                        unsigned cp = static_cast<unsigned>(std::strtoul(t.substr(p, 4).c_str(), nullptr, 16));
                        p += 4;
                        if (cp >= 0xD800 && cp < 0xDC00 && p + 6 <= t.size() && t[p] == '\\' && t[p + 1] == 'u') {
                            const unsigned lo = static_cast<unsigned>(std::strtoul(t.substr(p + 2, 4).c_str(), nullptr, 16));
                            p += 6;
                            cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                        }
                        putUtf8(out, cp);
                        break;
                    }
                    default: out += c; break;
                }
            }
            if (p < t.size()) ++p; else ok = false;
            return out;
        }
        Value value() {
            ws();
            Value v;
            if (p >= t.size()) { ok = false; return v; }
            const char c = t[p];
            if (c == '{') {
                ++p; v.kind = Value::Object;
                if (eat('}')) return v;
                do { ws(); std::string k = string(); if (!eat(':')) { ok = false; return v; } v.o.emplace_back(k, value()); } while (ok && eat(','));
                if (!eat('}')) ok = false;
            } else if (c == '[') {
                ++p; v.kind = Value::Array;
                if (eat(']')) return v;
                do v.a.push_back(value()); while (ok && eat(','));
                if (!eat(']')) ok = false;
            } else if (c == '"') { v.kind = Value::String; v.s = string(); }
            else if (t.compare(p, 4, "true") == 0) { v.kind = Value::Bool; v.b = true; p += 4; }
            else if (t.compare(p, 5, "false") == 0) { v.kind = Value::Bool; p += 5; }
            else if (t.compare(p, 4, "null") == 0) { p += 4; }
            else {
                char* e = nullptr;
                v.kind = Value::Number;
                v.n = std::strtod(t.c_str() + p, &e);
                if (e == t.c_str() + p) ok = false;
                p = static_cast<std::size_t>(e - t.c_str());
            }
            return v;
        }
    };

    inline void escape(std::string& out, const std::string& s) {
        out += '"';
        for (unsigned char c : s) {
            if (c == '"' || c == '\\') { out += '\\'; out += static_cast<char>(c); }
            else if (c == '\n') out += "\\n";
            else if (c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); out += b; }
            else out += static_cast<char>(c);
        }
        out += '"';
    }
}  // namespace detail

inline bool parse(const std::string& text, Value& out) {
    detail::Parser ps{text};
    out = ps.value();
    ps.ws();
    return ps.ok && ps.p == text.size();
}

inline void write(std::string& out, const Value& v, int indent = -1, int depth = 0) {
    auto nl = [&](int d) { if (indent >= 0) { out += '\n'; out.append(static_cast<std::size_t>(indent * d), ' '); } };
    switch (v.kind) {
        case Value::Null: out += "null"; break;
        case Value::Bool: out += v.b ? "true" : "false"; break;
        case Value::Number: {
            char b[32];
            if (v.n == static_cast<double>(static_cast<long long>(v.n)) && v.n > -1e15 && v.n < 1e15) std::snprintf(b, sizeof b, "%lld", static_cast<long long>(v.n));
            else std::snprintf(b, sizeof b, "%.10g", v.n);
            out += b;
            break;
        }
        case Value::String: detail::escape(out, v.s); break;
        case Value::Array:
            out += '[';
            for (std::size_t i = 0; i < v.a.size(); ++i) { if (i) out += ','; nl(depth + 1); write(out, v.a[i], indent, depth + 1); }
            if (!v.a.empty()) nl(depth);
            out += ']';
            break;
        case Value::Object:
            out += '{';
            for (std::size_t i = 0; i < v.o.size(); ++i) {
                if (i) out += ',';
                nl(depth + 1);
                detail::escape(out, v.o[i].first);
                out += indent >= 0 ? ": " : ":";
                write(out, v.o[i].second, indent, depth + 1);
            }
            if (!v.o.empty()) nl(depth);
            out += '}';
            break;
    }
}

inline std::string dump(const Value& v, int indent = -1) { std::string s; write(s, v, indent); return s; }

}  // namespace mj
