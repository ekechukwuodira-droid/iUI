// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/rendering/icons/icons.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>

namespace iui {

namespace {
std::string to_lower_key(std::string_view sv) {
    std::string out(sv.size(), '\0');
    for (std::size_t i = 0; i < sv.size(); ++i)
        out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(sv[i])));
    return out;
}
} // namespace

bool Icons::has(std::string_view name) {
    return get(name) != nullptr;
}

const IconDefinition* Icons::get(std::string_view name) {
    if (name.empty()) return nullptr;
    const auto& m = detail::icon_map();
    auto it = m.find(to_lower_key(name));
    return it != m.end() ? &it->second : nullptr;
}

const std::vector<std::string>& Icons::names() {
    return detail::icon_names();
}

Color Icons::mute(Color argb) {
    std::uint32_t a = argb >> 24;
    std::uint32_t r = (argb >> 16) & 255u;
    std::uint32_t g = (argb >> 8) & 255u;
    std::uint32_t b = argb & 255u;
    double lum = 0.3 * r + 0.59 * g + 0.11 * b;
    auto v = static_cast<std::uint32_t>(std::clamp(std::lround(lum * 0.42 + 0xC4 * 0.58), 0L, 255L));
    return (a << 24) | (v << 16) | (v << 8) | v;
}

bool Icons::draw(DrawingContext& dc, std::string_view name, const Rect& box, Color color,
                 Color accent, float stroke_width, bool muted) {
    const IconDefinition* icon = get(name);
    if (!icon) return false;
    float size = std::min(box.width, box.height);
    if (size <= 0.f) return true;
    float scale = size / 24.f;
    Matrix m = Matrix::scaling(scale, scale).then(
        Matrix::translation(box.x + (box.width - size) * 0.5f, box.y + (box.height - size) * 0.5f));
    if (icon->is_layered()) {
        float k = std::clamp(scale, 0.75f, 1.5f);
        for (const auto& l : icon->layers) {
            Color c = muted ? mute(l.color) : l.color;
            if (l.stroke) dc.stroke_path(l.data, c, m, l.width * k, false, true);
            else dc.fill_path(l.data, c, m, 1.f, l.even_odd ? FillRule::EvenOdd : FillRule::NonZero);
        }
        return true;
    }
    if (!icon->fill.empty()) dc.fill_path(icon->fill, color, m, 1.f, FillRule::NonZero);
    if (!icon->stroke.empty()) dc.stroke_path(icon->stroke, color, m, stroke_width, false, true);
    if (!icon->accent.empty()) dc.fill_path(icon->accent, accent, m, 1.f, FillRule::NonZero);
    return true;
}

} // namespace iui
