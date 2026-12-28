#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace cs2log {

class JsonValue;
struct JsonEntry;

// Contiguous flat key-value list replacing std::map to eliminate tens of thousands of RB-tree node heap allocations
class FlatJsonObj {
public:
    using Entry = JsonEntry;
    using iterator = std::vector<JsonEntry>::iterator;
    using const_iterator = std::vector<JsonEntry>::const_iterator;

    FlatJsonObj();
    ~FlatJsonObj();
    FlatJsonObj(const FlatJsonObj&);
    FlatJsonObj& operator=(const FlatJsonObj&);
    FlatJsonObj(FlatJsonObj&&) noexcept;
    FlatJsonObj& operator=(FlatJsonObj&&) noexcept;

    iterator begin();
    iterator end();
    const_iterator begin() const;
    const_iterator end() const;
    bool empty() const;
    size_t size() const;
    void clear();
    void reserve(size_t n);
    const_iterator find(const std::string& k) const;
    iterator find(const std::string& k);
    JsonValue& operator[](const std::string& k);
    JsonValue& operator[](std::string&& k);
    void emplace_fast(std::string&& k, JsonValue&& v);

private:
    std::vector<JsonEntry> entries_;
};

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
    FlatJsonObj obj;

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

    inline const JsonValue* Get(const std::string& k) const;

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

struct JsonEntry {
    std::string first;
    JsonValue second;
    JsonEntry(std::string k, JsonValue v) : first(std::move(k)), second(std::move(v)) {}
};

inline FlatJsonObj::FlatJsonObj() = default;
inline FlatJsonObj::~FlatJsonObj() = default;
inline FlatJsonObj::FlatJsonObj(const FlatJsonObj&) = default;
inline FlatJsonObj& FlatJsonObj::operator=(const FlatJsonObj&) = default;
inline FlatJsonObj::FlatJsonObj(FlatJsonObj&&) noexcept = default;
inline FlatJsonObj& FlatJsonObj::operator=(FlatJsonObj&&) noexcept = default;

inline FlatJsonObj::iterator FlatJsonObj::begin() { return entries_.begin(); }
inline FlatJsonObj::iterator FlatJsonObj::end() { return entries_.end(); }
inline FlatJsonObj::const_iterator FlatJsonObj::begin() const { return entries_.begin(); }
inline FlatJsonObj::const_iterator FlatJsonObj::end() const { return entries_.end(); }
inline bool FlatJsonObj::empty() const { return entries_.empty(); }
inline size_t FlatJsonObj::size() const { return entries_.size(); }
inline void FlatJsonObj::clear() { entries_.clear(); }
inline void FlatJsonObj::reserve(size_t n) { entries_.reserve(n); }

inline FlatJsonObj::const_iterator FlatJsonObj::find(const std::string& k) const {
    for (auto it = entries_.begin(); it != entries_.end(); ++it) {
        if (it->first == k) return it;
    }
    return entries_.end();
}

inline FlatJsonObj::iterator FlatJsonObj::find(const std::string& k) {
    for (auto it = entries_.begin(); it != entries_.end(); ++it) {
        if (it->first == k) return it;
    }
    return entries_.end();
}

inline JsonValue& FlatJsonObj::operator[](const std::string& k) {
    auto it = find(k);
    if (it != entries_.end()) return it->second;
    entries_.emplace_back(k, JsonValue());
    return entries_.back().second;
}

inline JsonValue& FlatJsonObj::operator[](std::string&& k) {
    auto it = find(k);
    if (it != entries_.end()) return it->second;
    entries_.emplace_back(std::move(k), JsonValue());
    return entries_.back().second;
}

inline void FlatJsonObj::emplace_fast(std::string&& k, JsonValue&& v) {
    entries_.emplace_back(std::move(k), std::move(v));
}

inline const JsonValue* JsonValue::Get(const std::string& k) const {
    if (type != Type::Object) return nullptr;
    auto it = obj.find(k);
    return it == obj.end() ? nullptr : &it->second;
}

bool ParseJson(const std::string& text, JsonValue& out, std::string* err = nullptr);
std::string DumpJson(const JsonValue& val);

} // namespace cs2log
