// Nexus PC Control - minimal JSON parser/writer (no external dependencies).
// Parses Telegram Bot API responses and builds outgoing payloads.
#pragma once
#include <string>
#include <vector>
#include <cstdint>

namespace json {

class Value {
public:
    enum class Type { Null, Bool, Num, Str, Arr, Obj };

    Type type = Type::Null;
    bool b = false;
    double num = 0;
    std::string str;                                   // UTF-8 (Type::Str)
    std::vector<Value> arr;                            // Type::Arr
    std::vector<std::pair<std::string, Value>> obj;    // Type::Obj (ordered)

    Value() = default;

    static Value MakeStr(std::string s)   { Value v; v.type = Type::Str; v.str = std::move(s); return v; }
    static Value MakeBool(bool bo)        { Value v; v.type = Type::Bool; v.b = bo; return v; }
    static Value MakeNum(double d)        { Value v; v.type = Type::Num; v.num = d; return v; }
    static Value MakeInt(int64_t i)       { Value v; v.type = Type::Num; v.num = (double)i; return v; }
    static Value MakeArr()                { Value v; v.type = Type::Arr; return v; }
    static Value MakeObj()                { Value v; v.type = Type::Obj; return v; }

    bool IsNull() const { return type == Type::Null; }
    bool IsStr()  const { return type == Type::Str; }
    bool IsNum()  const { return type == Type::Num; }
    bool IsArr()  const { return type == Type::Arr; }
    bool IsObj()  const { return type == Type::Obj; }
    bool IsBool() const { return type == Type::Bool; }

    // Object access ------------------------------------------------------
    // Returns pointer to member or nullptr.
    const Value* Find(const std::string& key) const {
        if (type != Type::Obj) return nullptr;
        for (auto& kv : obj) if (kv.first == key) return &kv.second;
        return nullptr;
    }
    Value& Set(const std::string& key, Value v) {
        if (type != Type::Obj) { type = Type::Obj; obj.clear(); }
        for (auto& kv : obj) if (kv.first == key) { kv.second = std::move(v); return kv.second; }
        obj.emplace_back(key, std::move(v));
        return obj.back().second;
    }
    // Typed getters with defaults
    std::string GetString(const std::string& key, const std::string& def = "") const {
        auto* v = Find(key); return (v && v->IsStr()) ? v->str : def;
    }
    int64_t GetInt(const std::string& key, int64_t def = 0) const {
        auto* v = Find(key); return (v && v->IsNum()) ? (int64_t)v->num : def;
    }
    bool GetBool(const std::string& key, bool def = false) const {
        auto* v = Find(key); return (v && v->IsBool()) ? v->b : def;
    }
    int64_t AsInt(int64_t def = 0) const { return IsNum() ? (int64_t)num : def; }
    bool AsBool(bool def = false) const { return IsBool() ? b : def; }

    // Array access
    void Push(Value v) {
        if (type != Type::Arr) { type = Type::Arr; arr.clear(); }
        arr.push_back(std::move(v));
    }

    // Parse UTF-8 JSON text; throws std::runtime_error on failure.
    static Value Parse(const std::string& text);
    // Serialize to compact UTF-8 JSON
    std::string Dump() const;
};

} // namespace json
