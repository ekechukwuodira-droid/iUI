// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <optional>
#include "iui/media/time/time.hpp"

namespace iui::media {

enum class TimeDisplayMode { Timecode, Clock };

/// Play/pause, stop, go-to-start, record, loop and a big timecode readout. Stateless request pattern: the widget raises
/// events, the host updates the engine and then sets is_playing / is_recording / loop_enabled.
class TransportBar final : public MediaControl {
public:
    bool show_record_button = false;
    std::optional<FrameRate> frame_rate;
    TimeDisplayMode display_mode = TimeDisplayMode::Timecode;
    void set_playing(bool v) { if (playing_ != v) { playing_ = v; invalidate_render(); } }
    void set_recording(bool v) { if (recording_ != v) { recording_ = v; invalidate_render(); } }
    void set_loop_enabled(bool v) { if (loop_ != v) { loop_ = v; invalidate_render(); } }
    void set_position(double s) { if (position_ != s) { position_ = s; invalidate_render(); } }
    bool is_playing() const { return playing_; }

    Event<> go_to_start_requested, play_pause_requested, stop_requested, record_requested;
    Event<bool> loop_toggle_requested;
    Event<TimeDisplayMode> display_mode_changed;

    enum class Part { None, ToStart, Play, Stop, Record, Loop, Display };
    Rect part_rect(Part p) const;                 // widget-local; exposed for hit testing and tests
    void render(DrawingContext& dc) override;

protected:
    Size preferred_size() const override { return {420, 40}; }
    bool on_pointer_down(PointerEventArgs& e, Point p) override;
    bool on_pointer_move(PointerEventArgs& e, Point p) override;
    bool on_pointer_up(PointerEventArgs& e, Point p) override;
    bool on_key_down(KeyEventArgs& e) override;

private:
    std::vector<Part> order() const;
    Part hit_test_part(Point p) const;
    void draw_icon(DrawingContext& dc, Part part, const Rect& r) const;
    void activate(Part part);
    bool playing_ = false, recording_ = false, loop_ = false;
    double position_ = 0;
    Part hot_ = Part::None, pressed_ = Part::None;
};

} // namespace iui::media
