// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/media/base/types.hpp"
#include <cmath>

namespace iui::media {

const MediaTheme& MediaTheme::dark() {
    static const MediaTheme t = [] {
        MediaTheme m;
        m.background = rgb(0x14161A); m.surface = rgb(0x1E2127); m.surface_raised = rgb(0x2A2E36); m.border = rgb(0x3A3F4A);
        m.text = rgb(0xE6E8EB); m.text_dim = rgb(0x8B919C); m.accent = rgb(0x4DA3FF); m.accent_dim = rgb(0x2B5C94);
        m.grid = rgb(0x2E323B); m.selection = rgb(0x4DA3FF, 0.25f); m.playhead = rgb(0xFF5A5F);
        m.waveform_fill = rgb(0x5FD0A5); m.waveform_line = rgb(0x9BE8CB);
        m.meter_low = rgb(0x3DDC84); m.meter_mid = rgb(0xFFC83D); m.meter_high = rgb(0xFF4D4D); m.meter_clip = rgb(0xFF2020);
        m.letterbox = rgb(0x000000); m.overlay_line = rgb(0xFFFFFF, 0.55f);
        return m;
    }();
    return t;
}

const MediaTheme& MediaTheme::light() {
    static const MediaTheme t = [] {
        MediaTheme m;
        m.background = rgb(0xF4F5F7); m.surface = rgb(0xFFFFFF); m.surface_raised = rgb(0xE9EBEF); m.border = rgb(0xC9CDD4);
        m.text = rgb(0x1B1E24); m.text_dim = rgb(0x6B717C); m.accent = rgb(0x1F6FEB); m.accent_dim = rgb(0xB9D3FA);
        m.grid = rgb(0xE1E4E9); m.selection = rgb(0x1F6FEB, 0.20f); m.playhead = rgb(0xE5383B);
        m.waveform_fill = rgb(0x1E9E74); m.waveform_line = rgb(0x137A58);
        m.meter_low = rgb(0x2BB673); m.meter_mid = rgb(0xE6A700); m.meter_high = rgb(0xE03131); m.meter_clip = rgb(0xD00000);
        m.letterbox = rgb(0x000000); m.overlay_line = rgb(0xFFFFFF, 0.7f);
        return m;
    }();
    return t;
}

MediaControl::MediaControl() {
    pointer_pressed.connect([this](PointerEventArgs& e) { if (enabled() && on_pointer_down(e, local(e.position))) e.handled = true; });
    pointer_moved.connect([this](PointerEventArgs& e) { if (on_pointer_move(e, local(e.position))) e.handled = true; });
    pointer_released.connect([this](PointerEventArgs& e) { if (on_pointer_up(e, local(e.position))) e.handled = true; });
    pointer_wheel.connect([this](PointerEventArgs& e) {
        if (e.horizontal_wheel) return;
        if (enabled() && on_wheel(e, local(e.position), static_cast<float>(e.wheel_delta) / 120.f)) e.handled = true;
    });
    key_down.connect([this](KeyEventArgs& e) { if (enabled() && on_key_down(e)) e.handled = true; });
}

Size MediaControl::measure_core(Size) {
    const Size p = preferred_size();
    return {is_nan(width()) ? p.width : width(), is_nan(height()) ? p.height : height()};
}

void MediaControl::draw_text(DrawingContext& dc, const std::string& text, const Rect& r, Color c, float size, TextAlign align, bool mono) const {
    if (text.empty()) return;
    TextStyle style; style.family = mono ? "Consolas" : "Segoe UI"; style.size = size;
    const float lh = TextMeasurement::metrics(style).line_height;
    const float tw = TextMeasurement::width(text, style);
    const float y = r.y + std::max(0.f, std::round((r.height - lh) / 2.f));
    float x = r.x;
    if (align == TextAlign::Center) x = r.x + std::max(0.f, std::round((r.width - tw) / 2.f));
    else if (align == TextAlign::Right) x = r.x + std::max(0.f, r.width - tw);
    dc.text({x, y, std::max(1.f, tw + 2.f), lh + 2.f}, text, c, size, 400, style.family);
}

} // namespace iui::media
