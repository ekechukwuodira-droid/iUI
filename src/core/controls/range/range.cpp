// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/controls/range/range.hpp"
#include "iui/core/window/window.hpp"
#include <cmath>
#include <limits>

namespace iui {

void RangeBase::set_value(double v) {
    double c = std::clamp(v, min_, max_);
    if (std::fabs(c - value_) <= std::numeric_limits<double>::epsilon()) return;
    value_ = c;
    value_changed.emit();
    invalidate_render();
}

Size ProgressBar::measure_core(Size available) {
    return {is_finite(available.width) ? std::min(available.width, 160.f) : 160.f, 12.f};
}

void ProgressBar::render(DrawingContext& dc) {
    float pr = (maximum() == minimum()) ? 0.f : static_cast<float>((value() - minimum()) / (maximum() - minimum()));
    dc.stroke_rect(bounds(), 0xFF888888u, 1.f, 2.f);
    dc.fill_rect({bounds().x, bounds().y, bounds().width * pr, bounds().height}, 0xFF3A78D4u, 1.f, 2.f);
}

Slider::Slider() {
    set_focusable(true);
    key_down.connect([this](KeyEventArgs& e) {
        double d = (e.key == Keys::PageUp || e.key == Keys::PageDown) ? large_change : small_change;
        if (e.key == Keys::Left || e.key == Keys::Down || e.key == Keys::PageDown) { set_value(value() - d); e.handled = true; }
        else if (e.key == Keys::Right || e.key == Keys::Up || e.key == Keys::PageUp) { set_value(value() + d); e.handled = true; }
    });
    pointer_pressed.connect([this](PointerEventArgs& e) {
        if (e.is_primary() && enabled()) {
            dragging_ = true;
            if (auto* w = window()) w->input().mouse_capture.capture(this);
            apply_pointer(e);
        }
    });
    pointer_moved.connect([this](PointerEventArgs& e) {
        if (dragging_ && (has_flag(e.buttons, PointerButtons::Left) || e.is_primary())) apply_pointer(e);
    });
    auto end_drag = [this]() {
        dragging_ = false;
        if (auto* w = window(); w && w->input().mouse_capture.captured() == this) w->input().mouse_capture.release();
    };
    pointer_released.connect([end_drag](PointerEventArgs&) { end_drag(); });
    pointer_capture_lost.connect([end_drag]() { end_drag(); });
}

void Slider::apply_pointer(PointerEventArgs& e) {
    if (!enabled() || bounds().width <= 0.f || bounds().height <= 0.f) return;
    double f = is_vertical
        ? 1.0 - std::clamp(static_cast<double>((e.position.y - bounds().y) / bounds().height), 0.0, 1.0)
        : std::clamp(static_cast<double>((e.position.x - bounds().x) / bounds().width), 0.0, 1.0);
    if (is_direction_reversed) f = 1.0 - f;
    set_value(minimum() + (maximum() - minimum()) * f);
    e.handled = true;
}

Size Slider::measure_core(Size) {
    return is_vertical ? Size{24.f, 140.f} : Size{160.f, 24.f};
}

void Slider::render(DrawingContext& dc) {
    float ratio = (maximum() == minimum()) ? 0.f : static_cast<float>((value() - minimum()) / (maximum() - minimum()));
    if (is_direction_reversed) ratio = 1.f - ratio;
    Rect sb = bounds();
    constexpr float track = 4.f, thumb = 14.f;
    Color on = enabled() ? 0xFF0067C0u : 0xFFA9B0B8u;
    if (is_vertical) {
        float x = sb.x + sb.width * 0.5f;
        float y = sb.bottom() - ratio * sb.height;
        dc.fill_rect({x - track * 0.5f, sb.y, track, sb.height}, 0xFFD5DBE1u, 1.f, 2.f);
        dc.fill_rect({x - track * 0.5f, y, track, std::max(0.f, sb.bottom() - y)}, on, 1.f, 2.f);
        Rect t{x - thumb * 0.5f, std::clamp(y - thumb * 0.5f, sb.y - thumb * 0.5f, sb.bottom() - thumb * 0.5f), thumb, thumb};
        dc.fill_ellipse(t, 0xFFFFFFFFu);
        dc.stroke_ellipse(t, on, 2.f);
    } else {
        float y = sb.y + sb.height * 0.5f;
        float x = sb.x + ratio * sb.width;
        dc.fill_rect({sb.x, y - track * 0.5f, sb.width, track}, 0xFFD5DBE1u, 1.f, 2.f);
        dc.fill_rect({sb.x, y - track * 0.5f, std::max(0.f, x - sb.x), track}, on, 1.f, 2.f);
        Rect t{x - thumb * 0.5f, y - thumb * 0.5f, thumb, thumb};
        dc.fill_ellipse(t, 0xFFFFFFFFu);
        dc.stroke_ellipse(t, on, 2.f);
    }
    if (is_focused()) dc.stroke_rect({sb.x - 3.f, sb.y - 2.f, sb.width + 6.f, sb.height + 4.f}, 0xFF5B9BE6u, 1.f, 4.f);
}

} // namespace iui
