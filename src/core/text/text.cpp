// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/text/text.hpp"
#include <algorithm>
#include <cstring>
#include "iui/core/platform/platform.hpp"

namespace iui {

namespace {
float char_factor(char32_t c) {
    if (c == ' ') return 0.30f;
    if (c < 128 && std::strchr("iIl.,:;!|'`", static_cast<int>(c))) return 0.28f;
    if (c == 'm' || c == 'w' || c == 'M' || c == 'W') return 0.85f;
    if (c < 128 && c >= 'A' && c <= 'Z') return 0.65f;
    if (c >= 0x2E80) return 1.0f; // CJK and other wide scripts
    return 0.55f;
}

int utf8_decode_one(std::string_view s, std::size_t i, char32_t& cp) {
    unsigned char b = static_cast<unsigned char>(s[i]);
    cp = b;
    int len = 1;
    if (b >= 0xF0) { cp = b & 0x07; len = 4; }
    else if (b >= 0xE0) { cp = b & 0x0F; len = 3; }
    else if (b >= 0xC0) { cp = b & 0x1F; len = 2; }
    int actual = 1;
    for (int k = 1; k < len && i + static_cast<std::size_t>(k) < s.size(); ++k) {
        unsigned char c = static_cast<unsigned char>(s[i + static_cast<std::size_t>(k)]);
        if ((c & 0xC0) != 0x80) break;
        cp = (cp << 6) | (c & 0x3F);
        ++actual;
    }
    return actual;
}
} // namespace

std::vector<float> ITextMeasurer::caret_stops(std::string_view utf8, const TextStyle& style) const {
    std::vector<float> stops(utf8.size() + 1, 0.f);
    for (std::size_t i = 0; i < utf8.size();) {
        char32_t cp = 0;
        int len = utf8_decode_one(utf8, i, cp);
        float w = width(utf8.substr(0, i), style);
        for (int k = 0; k < len; ++k) stops[i + static_cast<std::size_t>(k)] = w;
        i += static_cast<std::size_t>(len);
    }
    stops[utf8.size()] = width(utf8, style);
    return stops;
}

float EstimatedTextMeasurer::width(std::string_view s, const TextStyle& style) const {
    float w = 0;
    for (std::size_t i = 0; i < s.size();) {
        char32_t cp = 0;
        int len = utf8_decode_one(s, i, cp);
        w += char_factor(cp);
        i += static_cast<std::size_t>(len);
    }
    return w * style.size * (style.weight >= 600 ? 1.06f : 1.f);
}

std::vector<float> EstimatedTextMeasurer::caret_stops(std::string_view s, const TextStyle& style) const {
    std::vector<float> stops(s.size() + 1, 0.f);
    float scale = style.size * (style.weight >= 600 ? 1.06f : 1.f);
    float x = 0.f;
    for (std::size_t i = 0; i < s.size();) {
        char32_t cp = 0;
        int len = utf8_decode_one(s, i, cp);
        for (int k = 0; k < len; ++k) stops[i + static_cast<std::size_t>(k)] = x;
        x += char_factor(cp) * scale;
        i += static_cast<std::size_t>(len);
    }
    stops[s.size()] = x;
    return stops;
}

FontMetrics EstimatedTextMeasurer::metrics(const TextStyle& style) const {
    float sz = std::max(1.f, style.size);
    return {sz * 0.93f, sz * 0.25f, sz * 1.25f};
}

namespace {
std::shared_ptr<ITextMeasurer> g_current;
bool g_explicit = false;
int g_version = -1;
}

ITextMeasurer& TextMeasurement::current() {
    if (!g_explicit && (!g_current || g_version != PlatformServices::version())) {
        g_version = PlatformServices::version();
        auto* p = PlatformServices::current();
        g_current = (p ? p->text_measurer() : nullptr);
        if (!g_current) g_current = std::make_shared<EstimatedTextMeasurer>();
    }
    return *g_current;
}
void TextMeasurement::set_current(std::shared_ptr<ITextMeasurer> m) { g_current = std::move(m); g_explicit = true; }
void TextMeasurement::on_platform_changed() { if (!g_explicit) g_current.reset(); }
void TextMeasurement::clear_cache() {}

} // namespace iui
