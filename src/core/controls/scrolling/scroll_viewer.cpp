// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/controls/scrolling/scroll_viewer.hpp"
#include <algorithm>
#include <limits>

namespace iui {

ScrollViewer::ScrollViewer() {
    set_clip_to_bounds(true);
    pointer_wheel.connect([this](PointerEventArgs& e) {
        if (e.handled || e.ctrl || e.wheel_delta == 0) return;
        float notches = static_cast<float>(e.wheel_delta) / 120.f;
        if (e.horizontal_wheel) {
            if (!can_scroll_horizontally()) return;
            scroll_to(offset_.x + notches * 48.f, offset_.y);
        } else if (e.shift) {
            if (!can_scroll_horizontally()) return;
            scroll_to(offset_.x - notches * 48.f, offset_.y);
        } else {
            if (!can_scroll_vertically()) return;
            mouse_wheel(notches);
        }
        e.handled = true;
    });
    key_down.connect([this](KeyEventArgs& e) {
        if (e.key == Keys::Down) { line_down(); e.handled = true; }
        else if (e.key == Keys::Up) { line_up(); e.handled = true; }
        else if (e.key == Keys::PageDown) { page_down(); e.handled = true; }
        else if (e.key == Keys::PageUp) { page_up(); e.handled = true; }
    });
}

void ScrollViewer::scroll_to(float x, float y) {
    Size ext = extent();
    float max_x = std::max(0.f, ext.width - viewport_.width);
    float max_y = std::max(0.f, ext.height - viewport_.height);
    Point next{std::clamp(x, 0.f, max_x), std::clamp(y, 0.f, max_y)};
    if (next == offset_) return;
    offset_ = next;
    scroll_changed.emit();
    if (content()) content()->invalidate_measure();
    invalidate_arrange();
    invalidate_render();
}

Size ScrollViewer::measure_core(Size available) {
    if (!content()) return {};
    constexpr float inf = std::numeric_limits<float>::infinity();
    // Without horizontal scrolling the content gets the viewport's width (text wraps, rows fit the viewer).
    const bool fit_width = !horizontal_scroll_bar_visibility && is_finite(available.width);
    content()->measure({fit_width ? available.width : inf, inf});
    Size d = content()->desired_size();
    return {is_finite(available.width) ? std::min(available.width, d.width) : d.width,
            is_finite(available.height) ? std::min(available.height, d.height) : d.height};
}

void ScrollViewer::arrange_core(const Rect& r) {
    Size sz{r.width, r.height};
    if (!(viewport_ == sz) && content()) content()->invalidate_measure();
    viewport_ = sz;
    if (content()) {
        // Measured without a width (a host that measures with infinite space): measure at the viewport's width now.
        if (!horizontal_scroll_bar_visibility) content()->measure({r.width, std::numeric_limits<float>::infinity()});
        Size d = content()->desired_size();
        const float w = horizontal_scroll_bar_visibility ? std::max(r.width, d.width) : r.width;
        content()->arrange({r.x - offset_.x, r.y - offset_.y, w, std::max(r.height, d.height)});
    }
}

} // namespace iui
