// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/publishing/rulers/rulers.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace iui::publishing {

Ruler::Ruler(Orientation orientation) : orientation_(orientation) {
    pointer_pressed.connect([this](PointerEventArgs& e) {
        if (e.button == PointerButton::Left) {
            dragging_ = true;
            guiding_ = false;
            e.handled = true;
        }
    });
    pointer_moved.connect([this](PointerEventArgs& e) {
        if (!dragging_ || e.buttons == PointerButtons::None) return;
        if (guiding_) {
            guide_drag_moved.emit(e);
            e.handled = true;
            return;
        }
        bool outside = (orientation_ == Orientation::Horizontal)
            ? (e.position.y > bounds().bottom())
            : (e.position.x > bounds().right());
        if (outside) {
            guiding_ = true;
            guide_drag_started.emit(e);
            guide_drag_moved.emit(e);
            e.handled = true;
        }
    });
    pointer_released.connect([this](PointerEventArgs& e) {
        bool guiding = guiding_;
        dragging_ = false;
        guiding_ = false;
        if (guiding) {
            guide_drag_ended.emit(e);
            e.handled = true;
        }
    });
}

void Ruler::set_origin(float v) {
    if (origin_ == v) return;
    origin_ = v;
    invalidate_render();
}

void Ruler::set_pixels_per_unit(float v) {
    float clamped = v <= 0.0f ? 0.0001f : v;
    if (ppu_ == clamped) return;
    ppu_ = clamped;
    invalidate_render();
}

void Ruler::set_flip_vertical(bool v) {
    if (flip_y_ == v) return;
    flip_y_ = v;
    invalidate_render();
}

void Ruler::set_marker(std::optional<float> m) {
    if (marker_ == m) return;
    marker_ = m;
    invalidate_render();
}

Size Ruler::measure_core(Size available) {
    if (orientation_ == Orientation::Horizontal) {
        return {std::isnan(width()) ? available.width : width(), thickness};
    }
    return {thickness, std::isnan(height()) ? available.height : height()};
}

double Ruler::nice_step(float pixels_per_unit, float min_spacing) {
    double raw = static_cast<double>(min_spacing) / std::max(1e-9, static_cast<double>(pixels_per_unit));
    double mag = std::pow(10.0, std::floor(std::log10(raw)));
    for (double m : {1.0, 2.0, 5.0, 10.0}) {
        if (m * mag >= raw - 1e-12) return m * mag;
    }
    return 10.0 * mag;
}

std::vector<RulerTick> Ruler::compute_ticks(float origin, float pixels_per_unit, float length,
                                            bool flip, float min_major_spacing) {
    std::vector<RulerTick> ticks;
    double major = nice_step(pixels_per_unit, min_major_spacing);
    double mag = std::pow(10.0, std::floor(std::log10(major)));
    int lead_digit = static_cast<int>(std::llround(major / mag));
    int divisions = (lead_digit == 2) ? 4 : 10;
    double minor = major / divisions;

    auto value_at = [&](float pos) -> double {
        return flip ? (origin - pos) / static_cast<double>(pixels_per_unit)
                    : (pos - origin) / static_cast<double>(pixels_per_unit);
    };
    double a = value_at(0.0f);
    double b = value_at(length);
    double lo = std::min(a, b);
    double hi = std::max(a, b);
    double first = std::ceil(lo / minor);
    double last = std::floor(hi / minor);
    if (last - first > 20000.0) return ticks;

    for (double k = first; k <= last; k += 1.0) {
        double v = k * minor;
        float pos = flip ? origin - static_cast<float>(v * pixels_per_unit)
                         : origin + static_cast<float>(v * pixels_per_unit);
        long long idx = std::llround(k) % divisions;
        if (idx < 0) idx += divisions;
        TickKind kind = (idx == 0) ? TickKind::Major
                      : (divisions == 10 && idx == 5 ? TickKind::Medium : TickKind::Minor);
        double clean_v = std::abs(v) < minor * 1e-6 ? 0.0 : v;
        ticks.push_back({clean_v, pos, kind});
    }
    return ticks;
}

std::string Ruler::format_tick(double v) {
    double rounded = std::round(v);
    if (std::abs(v - rounded) < 1e-9) {
        long long iv = static_cast<long long>(rounded);
        if (iv == 0) return "0";
        return std::to_string(iv);
    }
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.3f", v);
    std::string s(buf);
    while (!s.empty() && s.back() == '0') s.pop_back();
    if (!s.empty() && s.back() == '.') s.pop_back();
    return s;
}

void Ruler::render(DrawingContext& dc) {
    dc.fill_rect(bounds(), ProTheme::panel);
    bool horizontal = (orientation_ == Orientation::Horizontal);
    float length = horizontal ? bounds().width : bounds().height;
    bool flip = !horizontal && flip_y_;
    dc.push_clip(bounds());
    for (const auto& t : compute_ticks(origin_, ppu_, length, flip)) {
        float sz = t.kind == TickKind::Major ? thickness * 0.6f
                 : t.kind == TickKind::Medium ? thickness * 0.4f : thickness * 0.22f;
        if (horizontal) {
            float x = bounds().x + t.position;
            dc.line({x, bounds().bottom() - sz}, {x, bounds().bottom()}, ProTheme::subtle_text);
            if (t.kind == TickKind::Major) {
                dc.text({x + 2.0f, bounds().y + 1.0f, 60.0f, 12.0f}, format_tick(t.value), ProTheme::subtle_text, 9.0f);
            }
        } else {
            float y = bounds().y + t.position;
            dc.line({bounds().right() - sz, y}, {bounds().right(), y}, ProTheme::subtle_text);
            if (t.kind == TickKind::Major) {
                dc.text({bounds().x + 1.0f, y + 1.0f, thickness - 2.0f, 12.0f}, format_tick(t.value), ProTheme::subtle_text, 8.0f);
            }
        }
    }
    if (marker_.has_value()) {
        float m = *marker_;
        if (horizontal) dc.line({bounds().x + m, bounds().y}, {bounds().x + m, bounds().bottom()}, ProTheme::accent);
        else dc.line({bounds().x, bounds().y + m}, {bounds().right(), bounds().y + m}, ProTheme::accent);
    }
    dc.pop_clip();
    if (horizontal) dc.line({bounds().x, bounds().bottom() - 0.5f}, {bounds().right(), bounds().bottom() - 0.5f}, ProTheme::border);
    else dc.line({bounds().right() - 0.5f, bounds().y}, {bounds().right() - 0.5f, bounds().bottom()}, ProTheme::border);
}

} // namespace iui::publishing
