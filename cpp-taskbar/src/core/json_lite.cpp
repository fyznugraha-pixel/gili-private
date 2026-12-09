#include "core/json_lite.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace gili {

namespace {

class Parser {
public:
    explicit Parser(const std::string& s) : src_(s) {}

    std::optional<JsonValue> parse() {
        skip_ws();
        auto val = parse_value();
        if (!val) return std::nullopt;
        skip_ws();
        if (pos_ != src_.size()) return std::nullopt;
        return val;
    }

private:
    const std::string& src_;
    size_t pos_ = 0;

    void skip_ws() {
        while (pos_ < src_.size()) {
            char c = src_[pos_];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                ++pos_;
            } else {
                break;
            }
        }
    }

    bool consume(char expected) {
        if (pos_ < src_.size() && src_[pos_] == expected) {
            ++pos_;
            return true;
        }
        return false;
    }

    std::optional<JsonValue> parse_value() {
        skip_ws();
        if (pos_ >= src_.size()) return std::nullopt;
        char c = src_[pos_];
        if (c == '{') return parse_object();
        if (c == '[') return parse_array();
        if (c == '"') {
            auto s = parse_string();
            if (!s) return std::nullopt;
            return JsonValue(std::move(*s));
        }
        if (c == 't' && src_.compare(pos_, 4, "true") == 0) {
            pos_ += 4;
            return JsonValue(true);
        }
        if (c == 'f' && src_.compare(pos_, 5, "false") == 0) {
            pos_ += 5;
            return JsonValue(false);
        }
        if (c == 'n' && src_.compare(pos_, 4, "null") == 0) {
            pos_ += 4;
            return JsonValue(nullptr);
        }
        if (c == '-' || (c >= '0' && c <= '9')) {
            return parse_number();
        }
        return std::nullopt;
    }

    static void append_utf8(std::string& out, uint32_t cp) {
        if (cp <= 0x7F) {
            out.push_back(static_cast<char>(cp));
        } else if (cp <= 0x7FF) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp <= 0xFFFF) {
            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }

    std::optional<uint32_t> parse_hex4() {
        if (pos_ + 4 > src_.size()) return std::nullopt;
        uint32_t v = 0;
        for (int i = 0; i < 4; ++i) {
            char c = src_[pos_++];
            v <<= 4;
            if (c >= '0' && c <= '9') v |= static_cast<uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') v |= static_cast<uint32_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= static_cast<uint32_t>(c - 'A' + 10);
            else return std::nullopt;
        }
        return v;
    }

    std::optional<std::string> parse_string() {
        if (!consume('"')) return std::nullopt;
        std::string out;
        while (pos_ < src_.size()) {
            char c = src_[pos_++];
            if (c == '"') return out;
            if (c == '\\') {
                if (pos_ >= src_.size()) return std::nullopt;
                char esc = src_[pos_++];
                switch (esc) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    case 'u': {
                        auto u1 = parse_hex4();
                        if (!u1) return std::nullopt;
                        uint32_t cp = *u1;
                        if (cp >= 0xD800 && cp <= 0xDBFF && pos_ + 2 <= src_.size()
                            && src_[pos_] == '\\' && src_[pos_ + 1] == 'u') {
                            pos_ += 2;
                            auto u2 = parse_hex4();
                            if (!u2) return std::nullopt;
                            if (*u2 >= 0xDC00 && *u2 <= 0xDFFF) {
                                cp = 0x10000 + (((cp - 0xD800) << 10) | (*u2 - 0xDC00));
                            }
                        }
                        append_utf8(out, cp);
                        break;
                    }
                    default:
                        return std::nullopt;
                }
            } else {
                out.push_back(c);
            }
        }
        return std::nullopt;
    }

    std::optional<JsonValue> parse_number() {
        const char* start = src_.c_str() + pos_;
        char* end = nullptr;
        double num = std::strtod(start, &end);
        if (end == start || !std::isfinite(num)) return std::nullopt;
        pos_ = static_cast<size_t>(end - src_.c_str());
        return JsonValue(num);
    }

    std::optional<JsonValue> parse_array() {
        consume('[');
        JsonArray arr;
        skip_ws();
        if (consume(']')) return JsonValue(std::move(arr));
        while (true) {
            auto elem = parse_value();
            if (!elem) return std::nullopt;
            arr.push_back(std::move(*elem));
            skip_ws();
            if (consume(']')) return JsonValue(std::move(arr));
            if (!consume(',')) return std::nullopt;
        }
    }

    std::optional<JsonValue> parse_object() {
        consume('{');
        JsonObject obj;
        skip_ws();
        if (consume('}')) return JsonValue(std::move(obj));
        while (true) {
            skip_ws();
            auto key = parse_string();
            if (!key) return std::nullopt;
            skip_ws();
            if (!consume(':')) return std::nullopt;
            auto val = parse_value();
            if (!val) return std::nullopt;
            obj.emplace(std::move(*key), std::move(*val));
            skip_ws();
            if (consume('}')) return JsonValue(std::move(obj));
            if (!consume(',')) return std::nullopt;
        }
    }
};

void write_escaped(std::string& out, const std::string& s) {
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
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(c));
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
        }
    }
    out.push_back('"');
}

void write_json(std::string& out, const JsonValue& val) {
    if (val.is_null()) {
        out += "null";
    } else if (val.is_bool()) {
        out += val.as_bool() ? "true" : "false";
    } else if (val.is_number()) {
        double n = val.as_number();
        if (!std::isfinite(n)) {
            out += "0";
        } else if (std::floor(n) == n && std::abs(n) < 9007199254740992.0) {
            char buf[32];
            std::snprintf(buf, sizeof(buf), "%.0f", n);
            out += buf;
        } else {
            char buf[64];
            std::snprintf(buf, sizeof(buf), "%.6g", n);
            out += buf;
        }
    } else if (val.is_string()) {
        write_escaped(out, val.as_string());
    } else if (val.is_array()) {
        out.push_back('[');
        const auto& arr = val.as_array();
        for (size_t i = 0; i < arr.size(); ++i) {
            if (i > 0) out.push_back(',');
            write_json(out, arr[i]);
        }
        out.push_back(']');
    } else if (val.is_object()) {
        out.push_back('{');
        const auto& obj = val.as_object();
        bool first = true;
        for (const auto& [k, v] : obj) {
            if (!first) out.push_back(',');
            first = false;
            write_escaped(out, k);
            out.push_back(':');
            write_json(out, v);
        }
        out.push_back('}');
    }
}

} // namespace

std::optional<JsonValue> parse_json(const std::string& input) {
    Parser p(input);
    return p.parse();
}

std::string stringify_json(const JsonValue& val) {
    std::string out;
    out.reserve(128);
    write_json(out, val);
    return out;
}

} // namespace gili
