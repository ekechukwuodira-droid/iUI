// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "iui/media/base/types.hpp"

namespace iui::media {

struct FrameRate {
    int numerator = 25, denominator = 1;
    bool drop_frame = false;
    double fps() const { return static_cast<double>(numerator) / denominator; }
    int nominal() const { return static_cast<int>(std::lround(fps())); }
    double frame_duration() const { return static_cast<double>(denominator) / numerator; }
    long long seconds_to_frames(double s) const { return static_cast<long long>(std::floor(s * fps() + 1e-6)); }
    double frames_to_seconds(long long f) const { return static_cast<double>(f) * frame_duration(); }
    double snap_to_frame(double s) const { return std::round(s * fps()) * frame_duration(); }
    static FrameRate f23976() { return {24000, 1001, false}; }
    static FrameRate f24() { return {24, 1, false}; }
    static FrameRate f25() { return {25, 1, false}; }
    static FrameRate f2997() { return {30000, 1001, false}; }
    static FrameRate f2997_drop() { return {30000, 1001, true}; }
    static FrameRate f30() { return {30, 1, false}; }
    static FrameRate f50() { return {50, 1, false}; }
    static FrameRate f5994_drop() { return {60000, 1001, true}; }
    static FrameRate f60() { return {60, 1, false}; }
};

struct Timecode {
    /// SMPTE HH:MM:SS:FF (";" before FF for drop-frame 29.97 / 59.94).
    static std::string format(double seconds, const FrameRate& rate);
    /// Wall-clock "m:ss" / "h:mm:ss" with optional decimals.
    static std::string format_clock(double seconds, int decimals = 0);
};

/// The shared time-axis model: ruler, waveform, timeline and filmstrip bind to ONE instance so they zoom, scroll and snap together.
class TimeViewport {
public:
    Event<> changed;
    double min_pixels_per_second = 0.05, max_pixels_per_second = 200000.0;
    double grid_seconds = 0;                       // 0 = no grid snapping

    double start() const { return start_; }
    double pixels_per_second() const { return pps_; }
    double view_width() const { return width_; }
    double visible_duration() const { return width_ / pps_; }
    double end() const { return start_ + visible_duration(); }
    double min_time() const { return min_time_; }
    double time_to_x(double t) const { return (t - start_) * pps_; }
    double x_to_time(double x) const { return start_ + x / pps_; }

    void set_scroll_limits(double min_time, double max_time);
    void set_view_width(double px);
    void zoom_at(double factor, double anchor_x);
    void set_scale(double pps, double anchor_x);
    void scroll_by_pixels(double dx) { apply(start_ + dx / pps_, pps_, false); }
    void scroll_to(double t) { apply(t, pps_, false); }
    void ensure_visible(double t, double margin = 0.1);   // page-style follow
    void center_on(double t) { apply(t - visible_duration() * 0.5, pps_, false); }
    void fit_range(double a, double b, double padding = 0.05);
    void set_snap_points(std::vector<double> pts);
    double snap(double t, double threshold_px = 8, bool use_grid = true) const;

    /// Ctrl+wheel zooms around the cursor; plain wheel scrolls.
    bool handle_wheel(float x, float notches, bool ctrl);

private:
    void apply(double start, double pps, bool force);
    double start_ = 0, pps_ = 100, width_ = 1, min_time_ = 0, max_time_ = std::numeric_limits<double>::infinity();
    std::vector<double> snap_points_;
};

/// A smooth playhead from sparse engine reports (report the AUDIBLE position: device position minus output latency).
class PlaybackClock {
public:
    using NowFn = std::function<std::int64_t()>;
    PlaybackClock();
    PlaybackClock(NowFn now_ticks, double ticks_per_second);
    double jump_threshold_seconds = 0.25, correction = 0.25;
    void report(double engine_position_seconds, bool playing, double rate = 1.0);
    double position() const { return position_at(now_()); }
    bool is_playing() const { return playing_; }
private:
    double position_at(std::int64_t now) const;
    NowFn now_;
    double tps_;
    double anchor_position_ = 0;
    std::int64_t anchor_ticks_ = 0;
    double rate_ = 1;
    bool playing_ = false;
};

/// Zoom-adaptive time ruler with playhead, loop region and click/drag scrubbing.
class TimeRuler final : public MediaControl {
public:
    explicit TimeRuler(std::shared_ptr<TimeViewport> viewport);
    std::shared_ptr<TimeViewport> viewport;
    std::optional<FrameRate> frame_rate;           // when set, scrubbing snaps to frames
    float min_label_spacing = 90;
    double playhead_time() const { return playhead_; }
    void set_playhead_time(double t) { if (playhead_ != t) { playhead_ = t; invalidate_render(); } }
    void set_loop_range(double start, double end, bool enabled) { loop_start_ = start; loop_end_ = end; loop_enabled_ = enabled; invalidate_render(); }
    Event<double> seek_requested;
    Event<> scrub_started, scrub_ended;

    /// Major tick step for a zoom level (seconds) and how many minor subdivisions it gets.
    static double choose_major_step(double pixels_per_second, double min_pixels, int& subdivisions);
    void render(DrawingContext& dc) override;

protected:
    Size preferred_size() const override { return {400, 28}; }
    void arrange_core(const Rect& r) override;
    bool on_pointer_down(PointerEventArgs& e, Point p) override;
    bool on_pointer_move(PointerEventArgs& e, Point p) override;
    bool on_pointer_up(PointerEventArgs& e, Point p) override;
    bool on_wheel(PointerEventArgs& e, Point p, float notches) override;

private:
    void seek_to_x(float x);
    double playhead_ = 0, loop_start_ = 0, loop_end_ = 0;
    bool loop_enabled_ = false, scrubbing_ = false;
};

} // namespace iui::media
