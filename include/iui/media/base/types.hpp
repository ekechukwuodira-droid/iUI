// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <string>
#include "iui/core/text/text.hpp"
#include "iui/core/visual/visual.hpp"

namespace iui::media {

enum class TextAlign { Left, Center, Right };
enum class Orientation { Horizontal, Vertical };

/// Design tokens for every media widget. Assign a different theme to re-skin an app.
struct MediaTheme {
    Color background{}, surface{}, surface_raised{}, border{}, text{}, text_dim{}, accent{}, accent_dim{}, grid{}, selection{},
          playhead{}, waveform_fill{}, waveform_line{}, meter_low{}, meter_mid{}, meter_high{}, meter_clip{}, letterbox{}, overlay_line{};
    float font_size = 11;
    static const MediaTheme& dark();
    static const MediaTheme& light();
};

/// Base of the media widgets: theme, local coordinates, text helper and virtual input handlers.
/// Capture is implicit: the input manager captures the pressed control until the button is released.
class MediaControl : public Control {
public:
    MediaControl();
    MediaTheme theme = MediaTheme::dark();

    float w() const { return bounds().width; }
    float h() const { return bounds().height; }

protected:
    virtual Size preferred_size() const { return {120, 40}; }
    virtual bool on_pointer_down(PointerEventArgs&, Point /*local*/) { return false; }
    virtual bool on_pointer_move(PointerEventArgs&, Point) { return false; }
    virtual bool on_pointer_up(PointerEventArgs&, Point) { return false; }
    virtual bool on_wheel(PointerEventArgs&, Point, float /*notches*/) { return false; }
    virtual bool on_key_down(KeyEventArgs&) { return false; }

    Size measure_core(Size available) override;
    Point local(Point p) const { return {p.x - bounds().x, p.y - bounds().y}; }
    Rect local_rect() const { return {bounds().x, bounds().y, bounds().width, bounds().height}; }
    /// Rectangle in window coordinates from widget-local ones.
    Rect abs(float x, float y, float width, float height) const { return {bounds().x + x, bounds().y + y, width, height}; }
    Point abs_pt(float x, float y) const { return {bounds().x + x, bounds().y + y}; }
    void draw_text(DrawingContext& dc, const std::string& text, const Rect& r, Color c, float size, TextAlign align = TextAlign::Left, bool mono = false) const;
};

} // namespace iui::media
