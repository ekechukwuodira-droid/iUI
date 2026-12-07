// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/media/video/video.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace iui::media {

Rect VideoLayout::compute_destination(Size frame, float par, Size view, VideoFitMode mode, float zoom, Point pan) {
    if (frame.width <= 0 || frame.height <= 0 || view.width <= 0 || view.height <= 0) return {};
    if (!(par > 0)) par = 1;
    const float dw = frame.width * par, dh = frame.height;
    float w, h;
    switch (mode) {
        case VideoFitMode::Stretch: w = view.width; h = view.height; break;
        case VideoFitMode::ActualSize: w = dw; h = dh; break;
        case VideoFitMode::Fill: { const float s = std::max(view.width / dw, view.height / dh); w = dw * s; h = dh * s; break; }
        default: { const float s = std::min(view.width / dw, view.height / dh); w = dw * s; h = dh * s; break; }
    }
    w *= zoom; h *= zoom;
    return {(view.width - w) * 0.5f + pan.x, (view.height - h) * 0.5f + pan.y, w, h};
}
Point VideoLayout::view_to_frame(Point p, const Rect& d, Size frame) {
    if (d.width <= 0 || d.height <= 0) return {};
    return {(p.x - d.x) / d.width * frame.width, (p.y - d.y) / d.height * frame.height};
}
Rect VideoLayout::safe_area(const Rect& d, float f) {
    const float w = d.width * f, h = d.height * f;
    return {d.center_x() - w * 0.5f, d.center_y() - h * 0.5f, w, h};
}

Rect VideoSurface::frame_rect() const {
    if (!frame) return {};
    return VideoLayout::compute_destination({static_cast<float>(frame->width), static_cast<float>(frame->height)}, frame->pixel_aspect,
                                            {w(), h()}, fit_mode, zoom, pan);
}

void VideoSurface::render(DrawingContext& dc) {
    dc.fill_rect(local_rect(), theme.letterbox);
    if (!frame) { draw_text(dc, "No video", local_rect(), theme.text_dim, theme.font_size + 1, TextAlign::Center); return; }
    Rect dest = frame_rect();
    dest.x += bounds().x; dest.y += bounds().y;                  // to window coordinates
    dc.push_clip(local_rect());
    dc.draw_rgba_surface(dest, frame->surface_id);
    const Color line = theme.overlay_line;
    if (show_safe_areas) {
        dc.stroke_rect(VideoLayout::safe_area(dest, action_safe), line);
        dc.stroke_rect(VideoLayout::safe_area(dest, title_safe), line);
    }
    if (show_thirds) {
        for (int i = 1; i <= 2; ++i) {
            const float x = dest.x + dest.width * static_cast<float>(i) / 3.f, y = dest.y + dest.height * static_cast<float>(i) / 3.f;
            dc.line({x, dest.y}, {x, dest.bottom()}, line);
            dc.line({dest.x, y}, {dest.right(), y}, line);
        }
    }
    if (show_center_cross) {
        dc.line({dest.center_x() - 8, dest.center_y()}, {dest.center_x() + 8, dest.center_y()}, line);
        dc.line({dest.center_x(), dest.center_y() - 8}, {dest.center_x(), dest.center_y() + 8}, line);
    }
    if (show_info) {
        const float pct = dest.width / (static_cast<float>(frame->width) * frame->pixel_aspect) * 100.f;
        char buf[48];
        std::snprintf(buf, sizeof buf, "%dx%d  %.0f%%", frame->width, frame->height, static_cast<double>(pct));
        draw_text(dc, buf, abs(8, h() - 22, w() - 16, 18), theme.text, theme.font_size);
    }
    dc.pop_clip();
}

bool VideoSurface::on_pointer_down(PointerEventArgs& e, Point p) {
    if (e.button == PointerButton::Left && e.click_count >= 2) { reset_view(); return true; }
    if (!(e.button == PointerButton::Middle || (e.button == PointerButton::Left && e.alt))) return false;
    panning_ = true; last_ = p;
    return true;
}
bool VideoSurface::on_pointer_move(PointerEventArgs&, Point p) {
    if (!panning_) return false;
    pan = {pan.x + p.x - last_.x, pan.y + p.y - last_.y};
    last_ = p;
    invalidate_render();
    return true;
}
bool VideoSurface::on_pointer_up(PointerEventArgs&, Point) { if (!panning_) return false; panning_ = false; return true; }
bool VideoSurface::on_wheel(PointerEventArgs& e, Point p, float notches) {
    if (notches == 0.f || !e.ctrl) return false;
    const float old = zoom, next = std::clamp(old * std::pow(1.15f, notches), 0.1f, 32.f);
    if (next == old) return true;
    // Keep the point under the cursor fixed: pan' = pan + (cursor - centre - pan) * (1 - k)
    const float k = next / old, cx = w() * 0.5f, cy = h() * 0.5f;
    pan = {pan.x + (p.x - cx - pan.x) * (1 - k), pan.y + (p.y - cy - pan.y) * (1 - k)};
    zoom = next;
    invalidate_render();
    return true;
}

} // namespace iui::media
