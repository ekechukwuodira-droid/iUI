// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/media/transport/transport.hpp"
#include <algorithm>
#include <cmath>

namespace iui::media {

namespace { constexpr float kPi = 3.14159265358979f; }

std::vector<TransportBar::Part> TransportBar::order() const {
    std::vector<Part> o{Part::ToStart, Part::Play, Part::Stop};
    if (show_record_button) o.push_back(Part::Record);
    o.push_back(Part::Loop);
    return o;
}

Rect TransportBar::part_rect(Part part) const {
    const float s = std::max(20.f, h() - 8.f), y = (h() - s) * 0.5f;
    float x = 4;
    for (Part p : order()) {
        if (p == part) return {x, y, s, s};
        x += s + 4;
    }
    if (part == Part::Display) { const float left = x + 8; return {left, 0, std::max(0.f, w() - left - 6), h()}; }
    return {};
}

TransportBar::Part TransportBar::hit_test_part(Point p) const {
    for (Part part : order()) if (part_rect(part).contains(p)) return part;
    return part_rect(Part::Display).contains(p) ? Part::Display : Part::None;
}

void TransportBar::render(DrawingContext& dc) {
    dc.fill_rect(local_rect(), theme.surface);
    for (Part part : order()) {
        const Rect r = part_rect(part);
        const bool active = (part == Part::Loop && loop_) || (part == Part::Record && recording_);
        const Color bg = pressed_ == part ? theme.border : active ? theme.accent_dim : hot_ == part ? theme.surface_raised : theme.surface;
        dc.fill_rect(abs(r.x, r.y, r.width, r.height), bg, 1, 4);
        draw_icon(dc, part, abs(r.x, r.y, r.width, r.height));
    }
    const Rect d = part_rect(Part::Display);
    const std::string text = display_mode == TimeDisplayMode::Timecode && frame_rate ? Timecode::format(position_, *frame_rate) : Timecode::format_clock(position_, 3);
    draw_text(dc, text, abs(d.x, d.y, d.width, d.height), theme.text, std::clamp(h() * 0.5f, 12.f, 28.f), TextAlign::Right, true);
}

void TransportBar::draw_icon(DrawingContext& dc, Part part, const Rect& r) const {
    const float cx = r.center_x(), cy = r.center_y(), s = r.width * 0.28f;
    const Color ink = enabled() ? theme.text : theme.text_dim;
    auto poly = [&](std::vector<Point> pts) { PathData p; p.polygon(pts); dc.fill_path(p.str(), ink); };
    switch (part) {
        case Part::ToStart:
            dc.fill_rect({cx - s, cy - s, 2, s * 2}, ink);
            poly({{cx + s, cy - s}, {cx + s, cy + s}, {cx - s + 3, cy}});
            break;
        case Part::Play:
            if (playing_) { dc.fill_rect({cx - s, cy - s, s * 0.8f, s * 2}, ink); dc.fill_rect({cx + s * 0.2f, cy - s, s * 0.8f, s * 2}, ink); }
            else poly({{cx - s * 0.8f, cy - s}, {cx - s * 0.8f, cy + s}, {cx + s, cy}});
            break;
        case Part::Stop: dc.fill_rect({cx - s, cy - s, s * 2, s * 2}, ink); break;
        case Part::Record: dc.fill_ellipse({cx - s, cy - s, s * 2, s * 2}, theme.meter_clip); break;
        case Part::Loop: {
            const float start = 0.35f * kPi, sweep = 1.6f * kPi, ea = start + sweep;
            PathData p;
            p.move_to(cx + s * std::cos(start), cy + s * std::sin(start))
             .arc_to(s, s, 0, true, true, cx + s * std::cos(ea), cy + s * std::sin(ea));
            dc.stroke_path(p.str(), ink, {}, 1.75f);
            const float ex = cx + s * std::cos(ea), ey = cy + s * std::sin(ea), nx = std::cos(ea), ny = std::sin(ea), tx = -std::sin(ea), ty = std::cos(ea);
            poly({{ex + tx * 4, ey + ty * 4}, {ex + nx * 3.5f, ey + ny * 3.5f}, {ex - nx * 3.5f, ey - ny * 3.5f}});
            break;
        }
        default: break;
    }
}

bool TransportBar::on_pointer_down(PointerEventArgs& e, Point p) {
    if (e.button != PointerButton::Left) return false;
    const Part part = hit_test_part(p);
    if (part == Part::None) return false;
    pressed_ = part;
    invalidate_render();
    return true;
}
bool TransportBar::on_pointer_move(PointerEventArgs&, Point p) {
    const Part part = hit_test_part(p);
    if (part != hot_) { hot_ = part; invalidate_render(); }
    return pressed_ != Part::None;
}
bool TransportBar::on_pointer_up(PointerEventArgs&, Point p) {
    if (pressed_ == Part::None) return false;
    const Part pressed = pressed_;
    const bool inside = hit_test_part(p) == pressed;
    pressed_ = Part::None;
    invalidate_render();
    if (inside) activate(pressed);
    return true;
}
bool TransportBar::on_key_down(KeyEventArgs& e) {
    if (e.key == Keys::Space) { play_pause_requested.emit(); return true; }
    if (e.key == Keys::Home) { go_to_start_requested.emit(); return true; }
    return false;
}
void TransportBar::activate(Part part) {
    switch (part) {
        case Part::ToStart: go_to_start_requested.emit(); break;
        case Part::Play: play_pause_requested.emit(); break;
        case Part::Stop: stop_requested.emit(); break;
        case Part::Record: record_requested.emit(); break;
        case Part::Loop: loop_toggle_requested.emit(!loop_); break;
        case Part::Display:
            display_mode = display_mode == TimeDisplayMode::Timecode ? TimeDisplayMode::Clock : TimeDisplayMode::Timecode;
            invalidate_render();
            display_mode_changed.emit(display_mode);
            break;
        default: break;
    }
}

} // namespace iui::media
