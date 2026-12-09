#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace gili {

struct JsonValue;
using JsonArray = std::vector<JsonValue>;
using JsonObject = std::map<std::string, JsonValue>;

struct JsonValue {
    using Storage = std::variant<std::nullptr_t, bool, double, std::string, JsonArray, JsonObject>;
    Storage value = nullptr;

    JsonValue() = default;
    JsonValue(std::nullptr_t) : value(nullptr) {}
    JsonValue(bool b) : value(b) {}
    JsonValue(int i) : value(static_cast<double>(i)) {}
    JsonValue(int64_t i) : value(static_cast<double>(i)) {}
    JsonValue(double d) : value(d) {}
    JsonValue(const char* s) : value(std::string(s)) {}
    JsonValue(std::string s) : value(std::move(s)) {}
    JsonValue(JsonArray a) : value(std::move(a)) {}
    JsonValue(JsonObject o) : value(std::move(o)) {}

    bool is_null() const { return std::holds_alternative<std::nullptr_t>(value); }
    bool is_bool() const { return std::holds_alternative<bool>(value); }
    bool is_number() const { return std::holds_alternative<double>(value); }
    bool is_string() const { return std::holds_alternative<std::string>(value); }
    bool is_array() const { return std::holds_alternative<JsonArray>(value); }
    bool is_object() const { return std::holds_alternative<JsonObject>(value); }

    bool as_bool(bool fallback = false) const {
        return is_bool() ? std::get<bool>(value) : fallback;
    }

    double as_number(double fallback = 0.0) const {
        return is_number() ? std::get<double>(value) : fallback;
    }

    const std::string& as_string() const {
        static const std::string kEmpty;
        return is_string() ? std::get<std::string>(value) : kEmpty;
    }

    const JsonArray& as_array() const {
        static const JsonArray kEmpty;
        return is_array() ? std::get<JsonArray>(value) : kEmpty;
    }

    const JsonObject& as_object() const {
        static const JsonObject kEmpty;
        return is_object() ? std::get<JsonObject>(value) : kEmpty;
    }

    const JsonValue* get(const std::string& key) const {
        if (!is_object()) return nullptr;
        const auto& obj = std::get<JsonObject>(value);
        auto it = obj.find(key);
        return it == obj.end() ? nullptr : &it->second;
    }

    std::string get_string(const std::string& key, const std::string& fallback = "") const {
        const auto* v = get(key);
        return (v && v->is_string()) ? v->as_string() : fallback;
    }

    bool get_bool(const std::string& key, bool fallback = false) const {
        const auto* v = get(key);
        return (v && v->is_bool()) ? v->as_bool(fallback) : fallback;
    }

    double get_number(const std::string& key, double fallback = 0.0) const {
        const auto* v = get(key);
        return (v && v->is_number()) ? v->as_number(fallback) : fallback;
    }
};

std::optional<JsonValue> parse_json(const std::string& input);
std::string stringify_json(const JsonValue& val);

} // namespace gili
