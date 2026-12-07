// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// Compact, zero-dependency JSON value, parser and serializer for core persistence (docking layouts, workspaces).
#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace iui {

class JsonValue {
public:
    using Array = std::vector<JsonValue>;
    using Object = std::map<std::string, JsonValue>;

    enum class Kind { Null, Bool, Number, String, Array, Object };

    JsonValue() : data_(std::monostate{}) {}
    JsonValue(std::nullptr_t) : data_(std::monostate{}) {}
    JsonValue(bool v) : data_(v) {}
    JsonValue(int v) : data_(static_cast<double>(v)) {}
    JsonValue(std::int64_t v) : data_(static_cast<double>(v)) {}
    JsonValue(float v) : data_(static_cast<double>(v)) {}
    JsonValue(double v) : data_(v) {}
    JsonValue(const char* s) : data_(std::string(s ? s : "")) {}
    JsonValue(std::string s) : data_(std::move(s)) {}
    JsonValue(Array a) : data_(std::move(a)) {}
    JsonValue(Object o) : data_(std::move(o)) {}

    static JsonValue object() { return JsonValue(Object{}); }
    static JsonValue array() { return JsonValue(Array{}); }

    Kind kind() const { return static_cast<Kind>(data_.index()); }
    bool is_null() const { return std::holds_alternative<std::monostate>(data_); }
    bool is_bool() const { return std::holds_alternative<bool>(data_); }
    bool is_number() const { return std::holds_alternative<double>(data_); }
    bool is_string() const { return std::holds_alternative<std::string>(data_); }
    bool is_array() const { return std::holds_alternative<Array>(data_); }
    bool is_object() const { return std::holds_alternative<Object>(data_); }

    bool as_bool(bool fallback = false) const { return is_bool() ? std::get<bool>(data_) : fallback; }
    double as_double(double fallback = 0.0) const { return is_number() ? std::get<double>(data_) : fallback; }
    float as_float(float fallback = 0.f) const { return is_number() ? static_cast<float>(std::get<double>(data_)) : fallback; }
    int as_int(int fallback = 0) const { return is_number() ? static_cast<int>(std::get<double>(data_)) : fallback; }
    const std::string& as_string() const { static const std::string kEmpty; return is_string() ? std::get<std::string>(data_) : kEmpty; }
    std::string as_string(const std::string& fallback) const { return is_string() ? std::get<std::string>(data_) : fallback; }
    const Array& as_array() const { static const Array kEmpty; return is_array() ? std::get<Array>(data_) : kEmpty; }
    Array& as_array() { if (!is_array()) data_ = Array{}; return std::get<Array>(data_); }
    const Object& as_object() const { static const Object kEmpty; return is_object() ? std::get<Object>(data_) : kEmpty; }
    Object& as_object() { if (!is_object()) data_ = Object{}; return std::get<Object>(data_); }

    bool contains(const std::string& key) const {
        return is_object() && std::get<Object>(data_).count(key) > 0;
    }
    const JsonValue* find(const std::string& key) const {
        if (!is_object()) return nullptr;
        const auto& o = std::get<Object>(data_);
        auto it = o.find(key);
        return it != o.end() ? &it->second : nullptr;
    }
    JsonValue& operator[](const std::string& key) { return as_object()[key]; }
    void push_back(JsonValue v) { as_array().push_back(std::move(v)); }

    std::string dump(int indent = -1) const;
    static std::optional<JsonValue> parse(std::string_view text);

private:
    std::variant<std::monostate, bool, double, std::string, Array, Object> data_;
};

} // namespace iui
