#include "json_min.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace cs2log {

namespace {

struct Parser {
    const char* p;
    const char* end;
    int depth = 0;

    void SkipWs() {
        while (p < end) {
            unsigned char c = (unsigned char)*p;
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') p++;
            else break;
        }
    }

    static void AppendUtf8(std::string& out, uint32_t cp) {
        if (cp <= 0x7Fu) {
            out.push_back((char)cp);
        } else if (cp <= 0x7FFu) {
            out.push_back((char)(0xC0u | (cp >> 6)));
            out.push_back((char)(0x80u | (cp & 0x3Fu)));
        } else if (cp <= 0xFFFFu) {
            out.push_back((char)(0xE0u | (cp >> 12)));
            out.push_back((char)(0x80u | ((cp >> 6) & 0x3Fu)));
            out.push_back((char)(0x80u | (cp & 0x3Fu)));
        } else {
            out.push_back((char)(0xF0u | (cp >> 18)));
            out.push_back((char)(0x80u | ((cp >> 12) & 0x3Fu)));
            out.push_back((char)(0x80u | ((cp >> 6) & 0x3Fu)));
            out.push_back((char)(0x80u | (cp & 0x3Fu)));
        }
    }

    bool ParseHex4(uint32_t& out) {
        if (end - p < 4) return false;
        uint32_t v = 0;
        for (int i = 0; i < 4; i++) {
            char c = p[i];
            v <<= 4;
            if (c >= '0' && c <= '9') v |= (uint32_t)(c - '0');
            else if (c >= 'a' && c <= 'f') v |= (uint32_t)(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= (uint32_t)(c - 'A' + 10);
            else return false;
        }
        p += 4;
        out = v;
        return true;
    }

    bool ParseString(std::string& out) {
        if (p >= end || *p != '"') return false;
        p++;
        out.clear();
        while (p < end) {
            char c = *p++;
            if (c == '"') return true;
            if (c == '\\') {
                if (p >= end) return false;
                char e = *p++;
                switch (e) {
                case '"': out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/': out.push_back('/'); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case 'u': {
                    uint32_t cp = 0;
                    if (!ParseHex4(cp)) return false;
                    if (cp >= 0xD800u && cp <= 0xDBFFu && end - p >= 6 && p[0] == '\\' && p[1] == 'u') {
                        p += 2;
                        uint32_t low = 0;
                        if (!ParseHex4(low)) return false;
                        if (low >= 0xDC00u && low <= 0xDFFFu) {
                            cp = 0x10000u + (((cp - 0xD800u) << 10) | (low - 0xDC00u));
                        }
                    }
                    AppendUtf8(out, cp);
                    break;
                }
                default: return false;
                }
            } else {
                out.push_back(c);
            }
        }
        return false;
    }

    bool ParseNumber(JsonValue& out) {
        const char* start = p;
        bool hasFrac = false;
        if (p < end && *p == '-') p++;
        if (p >= end || *p < '0' || *p > '9') return false;
        while (p < end && *p >= '0' && *p <= '9') p++;
        if (p < end && *p == '.') {
            hasFrac = true;
            p++;
            if (p >= end || *p < '0' || *p > '9') return false;
            while (p < end && *p >= '0' && *p <= '9') p++;
        }
        if (p < end && (*p == 'e' || *p == 'E')) {
            hasFrac = true;
            p++;
            if (p < end && (*p == '+' || *p == '-')) p++;
            if (p >= end || *p < '0' || *p > '9') return false;
            while (p < end && *p >= '0' && *p <= '9') p++;
        }
        std::string tmp(start, (size_t)(p - start));
        out.type = JsonValue::Type::Number;
        if (!hasFrac) {
            char* ep = nullptr;
            long long iv = std::strtoll(tmp.c_str(), &ep, 10);
            if (ep && *ep == '\0') {
                out.is_int = true;
                out.ival = iv;
                out.nval = (double)iv;
                return true;
            }
        }
        char* ep = nullptr;
        double dv = std::strtod(tmp.c_str(), &ep);
        if (!ep || *ep != '\0') return false;
        out.is_int = false;
        out.nval = dv;
        out.ival = (int64_t)dv;
        return true;
    }

    bool ParseValue(JsonValue& out) {
        if (++depth > 64) return false;
        SkipWs();
        if (p >= end) { depth--; return false; }
        char c = *p;
        bool ok = false;
        if (c == '"') {
            out.type = JsonValue::Type::String;
            ok = ParseString(out.sval);
        } else if (c == '{') {
            p++;
            out.type = JsonValue::Type::Object;
            SkipWs();
            if (p < end && *p == '}') {
                p++;
                ok = true;
            } else {
                ok = true;
                while (true) {
                    SkipWs();
                    std::string key;
                    if (!ParseString(key)) { ok = false; break; }
                    SkipWs();
                    if (p >= end || *p != ':') { ok = false; break; }
                    p++;
                    JsonValue val;
                    if (!ParseValue(val)) { ok = false; break; }
                    out.obj.emplace_fast(std::move(key), std::move(val));
                    SkipWs();
                    if (p < end && *p == ',') { p++; continue; }
                    if (p < end && *p == '}') { p++; break; }
                    ok = false; break;
                }
            }
        } else if (c == '[') {
            p++;
            out.type = JsonValue::Type::Array;
            SkipWs();
            if (p < end && *p == ']') {
                p++;
                ok = true;
            } else {
                ok = true;
                while (true) {
                    JsonValue elem;
                    if (!ParseValue(elem)) { ok = false; break; }
                    out.arr.push_back(std::move(elem));
                    SkipWs();
                    if (p < end && *p == ',') { p++; continue; }
                    if (p < end && *p == ']') { p++; break; }
                    ok = false; break;
                }
            }
        } else if (c == 't' && end - p >= 4 && std::memcmp(p, "true", 4) == 0) {
            p += 4;
            out = JsonValue::Bool(true);
            ok = true;
        } else if (c == 'f' && end - p >= 5 && std::memcmp(p, "false", 5) == 0) {
            p += 5;
            out = JsonValue::Bool(false);
            ok = true;
        } else if (c == 'n' && end - p >= 4 && std::memcmp(p, "null", 4) == 0) {
            p += 4;
            out = JsonValue::Null();
            ok = true;
        } else if (c == '-' || (c >= '0' && c <= '9')) {
            ok = ParseNumber(out);
        }
        depth--;
        return ok;
    }
};

void WriteEscaped(std::string& out, const std::string& s) {
    out.push_back('"');
    for (unsigned char c : s) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20) {
                char buf[8];
                std::snprintf(buf, sizeof(buf), "\\u%04x", (unsigned int)c);
                out += buf;
            } else {
                out.push_back((char)c);
            }
            break;
        }
    }
    out.push_back('"');
}

void DumpInto(std::string& out, const JsonValue& v) {
    switch (v.type) {
    case JsonValue::Type::Null:
        out += "null";
        break;
    case JsonValue::Type::Bool:
        out += v.bval ? "true" : "false";
        break;
    case JsonValue::Type::Number:
        if (v.is_int) {
            char buf[32];
            std::snprintf(buf, sizeof(buf), "%lld", (long long)v.ival);
            out += buf;
        } else if (!std::isfinite(v.nval)) {
            out += "null";
        } else {
            char buf[64];
            std::snprintf(buf, sizeof(buf), "%.15g", v.nval);
            out += buf;
        }
        break;
    case JsonValue::Type::String:
        WriteEscaped(out, v.sval);
        break;
    case JsonValue::Type::Array:
        out.push_back('[');
        for (size_t i = 0; i < v.arr.size(); i++) {
            if (i > 0) out.push_back(',');
            DumpInto(out, v.arr[i]);
        }
        out.push_back(']');
        break;
    case JsonValue::Type::Object:
        out.push_back('{');
        bool first = true;
        for (const auto& kv : v.obj) {
            if (!first) out.push_back(',');
            first = false;
            WriteEscaped(out, kv.first);
            out.push_back(':');
            DumpInto(out, kv.second);
        }
        out.push_back('}');
        break;
    }
}

} // namespace

bool ParseJson(const std::string& text, JsonValue& out, std::string* err) {
    const char* p = text.data();
    const char* end = p + text.size();
    // Skip UTF-8 BOM if present
    if (end - p >= 3 && (unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF) {
        p += 3;
    }
    Parser parser{p, end, 0};
    if (!parser.ParseValue(out)) {
        if (err) *err = "Invalid JSON syntax";
        return false;
    }
    parser.SkipWs();
    if (parser.p != parser.end) {
        if (err) *err = "Trailing data after JSON";
        return false;
    }
    return true;
}

std::string DumpJson(const JsonValue& val) {
    std::string out;
    out.reserve(256);
    DumpInto(out, val);
    return out;
}

} // namespace cs2log
