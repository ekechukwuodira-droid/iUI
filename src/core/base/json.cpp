// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/base/json.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace iui {

namespace {

void append_escaped(std::string& out, std::string_view s) {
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
                    std::snprintf(buf, sizeof buf, "\\u%04x", c);
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
        }
    }
    out.push_back('"');
}

void dump_impl(const JsonValue& v, std::string& out, int indent, int depth) {
    auto nl = [&](int d) {
        if (indent >= 0) {
            out.push_back('\n');
            out.append(static_cast<std::size_t>(indent * d), ' ');
        }
    };
    switch (v.kind()) {
        case JsonValue::Kind::Null: out += "null"; break;
        case JsonValue::Kind::Bool: out += v.as_bool() ? "true" : "false"; break;
        case JsonValue::Kind::Number: {
            double d = v.as_double();
            if (!std::isfinite(d)) { out += "null"; break; }
            if (d == std::trunc(d) && std::fabs(d) < 9e15) {
                char buf[32];
                std::snprintf(buf, sizeof buf, "%.0f", d);
                out += buf;
            } else {
                char buf[64];
                std::snprintf(buf, sizeof buf, "%.15g", d);
                out += buf;
            }
            break;
        }
        case JsonValue::Kind::String: append_escaped(out, v.as_string()); break;
        case JsonValue::Kind::Array: {
            const auto& a = v.as_array();
            out.push_back('[');
            for (std::size_t i = 0; i < a.size(); ++i) {
                if (i > 0) out.push_back(',');
                if (indent >= 0) nl(depth + 1);
                dump_impl(a[i], out, indent, depth + 1);
            }
            if (!a.empty() && indent >= 0) nl(depth);
            out.push_back(']');
            break;
        }
        case JsonValue::Kind::Object: {
            const auto& o = v.as_object();
            out.push_back('{');
            bool first = true;
            for (const auto& [k, val] : o) {
                if (!first) out.push_back(',');
                first = false;
                if (indent >= 0) nl(depth + 1);
                append_escaped(out, k);
                out += indent >= 0 ? ": " : ":";
                dump_impl(val, out, indent, depth + 1);
            }
            if (!o.empty() && indent >= 0) nl(depth);
            out.push_back('}');
            break;
        }
    }
}

struct Parser {
    std::string_view s;
    std::size_t i = 0;

    void skip_ws() {
        while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r')) ++i;
    }

    bool consume(std::string_view lit) {
        if (s.substr(i, lit.size()) == lit) { i += lit.size(); return true; }
        return false;
    }

    static void append_utf8(std::string& out, std::uint32_t cp) {
        if (cp < 0x80) out.push_back(static_cast<char>(cp));
        else if (cp < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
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

    bool parse_hex4(std::uint32_t& out) {
        if (i + 4 > s.size()) return false;
        out = 0;
        for (int k = 0; k < 4; ++k) {
            char c = s[i++];
            out <<= 4;
            if (c >= '0' && c <= '9') out |= static_cast<std::uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') out |= static_cast<std::uint32_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') out |= static_cast<std::uint32_t>(c - 'A' + 10);
            else return false;
        }
        return true;
    }

    std::optional<std::string> parse_string() {
        if (i >= s.size() || s[i] != '"') return std::nullopt;
        ++i;
        std::string out;
        while (i < s.size()) {
            char c = s[i++];
            if (c == '"') return out;
            if (c == '\\') {
                if (i >= s.size()) return std::nullopt;
                char e = s[i++];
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
                        std::uint32_t cp = 0;
                        if (!parse_hex4(cp)) return std::nullopt;
                        if (cp >= 0xD800 && cp <= 0xDBFF && i + 2 <= s.size() && s[i] == '\\' && s[i + 1] == 'u') {
                            i += 2;
                            std::uint32_t low = 0;
                            if (!parse_hex4(low)) return std::nullopt;
                            if (low >= 0xDC00 && low <= 0xDFFF) cp = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
                        }
                        append_utf8(out, cp);
                        break;
                    }
                    default: return std::nullopt;
                }
            } else {
                out.push_back(c);
            }
        }
        return std::nullopt;
    }

    std::optional<JsonValue> parse_number() {
        std::size_t start = i;
        if (i < s.size() && s[i] == '-') ++i;
        if (i >= s.size() || s[i] < '0' || s[i] > '9') return std::nullopt;
        while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++i;
        if (i < s.size() && s[i] == '.') {
            ++i;
            if (i >= s.size() || s[i] < '0' || s[i] > '9') return std::nullopt;
            while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++i;
        }
        if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
            ++i;
            if (i < s.size() && (s[i] == '+' || s[i] == '-')) ++i;
            if (i >= s.size() || s[i] < '0' || s[i] > '9') return std::nullopt;
            while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++i;
        }
        std::string tmp(s.substr(start, i - start));
        char* end = nullptr;
        double d = std::strtod(tmp.c_str(), &end);
        if (!end || end != tmp.c_str() + tmp.size()) return std::nullopt;
        return JsonValue(d);
    }

    std::optional<JsonValue> parse_value(int depth = 0) {
        if (depth > 128) return std::nullopt;
        skip_ws();
        if (i >= s.size()) return std::nullopt;
        char c = s[i];
        if (c == 'n') return consume("null") ? std::optional<JsonValue>(JsonValue(nullptr)) : std::nullopt;
        if (c == 't') return consume("true") ? std::optional<JsonValue>(JsonValue(true)) : std::nullopt;
        if (c == 'f') return consume("false") ? std::optional<JsonValue>(JsonValue(false)) : std::nullopt;
        if (c == '"') {
            auto str = parse_string();
            return str ? std::optional<JsonValue>(JsonValue(std::move(*str))) : std::nullopt;
        }
        if (c == '[') {
            ++i;
            JsonValue::Array arr;
            skip_ws();
            if (i < s.size() && s[i] == ']') { ++i; return JsonValue(std::move(arr)); }
            while (true) {
                auto elem = parse_value(depth + 1);
                if (!elem) return std::nullopt;
                arr.push_back(std::move(*elem));
                skip_ws();
                if (i >= s.size()) return std::nullopt;
                if (s[i] == ']') { ++i; return JsonValue(std::move(arr)); }
                if (s[i] != ',') return std::nullopt;
                ++i;
            }
        }
        if (c == '{') {
            ++i;
            JsonValue::Object obj;
            skip_ws();
            if (i < s.size() && s[i] == '}') { ++i; return JsonValue(std::move(obj)); }
            while (true) {
                skip_ws();
                auto key = parse_string();
                if (!key) return std::nullopt;
                skip_ws();
                if (i >= s.size() || s[i] != ':') return std::nullopt;
                ++i;
                auto val = parse_value(depth + 1);
                if (!val) return std::nullopt;
                obj[std::move(*key)] = std::move(*val);
                skip_ws();
                if (i >= s.size()) return std::nullopt;
                if (s[i] == '}') { ++i; return JsonValue(std::move(obj)); }
                if (s[i] != ',') return std::nullopt;
                ++i;
            }
        }
        if (c == '-' || (c >= '0' && c <= '9')) return parse_number();
        return std::nullopt;
    }
};

} // namespace

std::string JsonValue::dump(int indent) const {
    std::string out;
    dump_impl(*this, out, indent, 0);
    return out;
}

std::optional<JsonValue> JsonValue::parse(std::string_view text) {
    Parser p{text, 0};
    auto v = p.parse_value();
    if (!v) return std::nullopt;
    p.skip_ws();
    if (p.i != p.s.size()) return std::nullopt;
    return v;
}

} // namespace iui
