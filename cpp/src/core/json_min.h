#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace cs2log {

class JsonValue {
public:
    enum class Type { Null, Bool, Number, String, Array, Object };

    Type type = Type::Null;
    bool bval = false;
    double nval = 0.0;
    int64_t ival = 0;
    bool is_int = false;
    std::string sval;
    std::vector<JsonValue> arr;
    std::map<std::string, JsonValue> obj;

    JsonValue() = default;
    static JsonValue Null() { return JsonValue(); }
    static JsonValue Bool(bool b) { JsonValue v; v.type = Type::Bool; v.bval = b; return v; }
    static JsonValue Int(int64_t i) { JsonValue v; v.type = Type::Number; v.ival = i; v.nval = (double)i; v.is_int = true; return v; }
    static JsonValue Num(double d) { JsonValue v; v.type = Type::Number; v.nval = d; v.ival = (int64_t)d; v.is_int = false; return v; }
    static JsonValue Str(std::string s) { JsonValue v; v.type = Type::String; v.sval = std::move(s); return v; }
    static JsonValue Arr() { JsonValue v; v.type = Type::Array; return v; }
    static JsonValue Obj() { JsonValue v; v.type = Type::Object; return v; }

    bool IsNull() const { return type == Type::Null; }
    bool IsBool() const { return type == Type::Bool; }
    bool IsNum() const { return type == Type::Number; }
    bool IsStr() const { return type == Type::String; }
    bool IsArr() const { return type == Type::Array; }
    bool IsObj() const { return type == Type::Object; }

    const JsonValue* Get(const std::string& k) const {
        if (type != Type::Object) return nullptr;
        auto it = obj.find(k);
        return it == obj.end() ? nullptr : &it->second;
    }

    std::string AsStr(const std::string& def = "") const {
        return type == Type::String ? sval : def;
    }
    double AsDouble(double def = 0.0) const {
        return type == Type::Number ? nval : def;
    }
    int64_t AsInt64(int64_t def = 0) const {
        if (type != Type::Number) return def;
        return is_int ? ival : (int64_t)nval;
    }
    int AsInt(int def = 0) const { return (int)AsInt64(def); }
    bool AsBool(bool def = false) const { return type == Type::Bool ? bval : def; }
};

bool ParseJson(const std::string& text, JsonValue& out, std::string* err = nullptr);
std::string DumpJson(const JsonValue& val);

} // namespace cs2log
