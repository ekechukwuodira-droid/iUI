// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <array>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include "iui/media/parameters/parameters.hpp"
#include "iui/media/threading/threading.hpp"
#include "iui/media/time/time.hpp"

namespace iui::media {

/// Per-channel peak-meter behaviour: instant attack, linear (dB/s) release, timed peak-hold and a latching clip flag.
/// Pure logic, no rendering.
class MeterBallistics {
public:
    double floor_db = -90, release_db_per_second = 20, peak_hold_seconds = 1.5, peak_fall_db_per_second = 12, clip_threshold = 0.99999;
    MeterBallistics() { level_db_ = peak_db_ = floor_db; }
    double level_db() const { return level_db_; }
    double peak_db() const { return peak_db_; }
    bool clipped() const { return clipped_; }
    /// Feeds the loudest linear peak seen since the last update. Returns true if the display should repaint.
    bool update(double linear_peak, double dt);
    void reset_clip() { clipped_ = false; }
    void reset();
private:
    double level_db_, peak_db_, hold_ = 0;
    bool clipped_ = false;
};

/// Multi-channel peak meter fed from the audio thread through a LevelBridge (wait-free) or set_peak() on the UI thread.
/// Repaints only while something is moving. Click to reset the clip LEDs and peak-hold.
class LevelMeter final : public MediaControl {
public:
    explicit LevelMeter(int channels, std::shared_ptr<LevelBridge> bridge = nullptr);
    std::shared_ptr<LevelBridge> bridge;
    Orientation orientation = Orientation::Vertical;
    double min_db = -60, max_db = 6, low_zone_top_db = -18, mid_zone_top_db = -6;
    bool show_scale = true, show_peak_hold = true;
    int channels() const { return static_cast<int>(ch_.size()); }
    MeterBallistics& channel(int i) { return ch_[static_cast<std::size_t>(i)]; }
    void set_peak(int channel, float linear_peak);
    void reset_clip_and_peaks();
    bool wants_tick() const override { return true; }
    void tick(double dt) override;
    void render(DrawingContext& dc) override;
protected:
    Size preferred_size() const override;
    bool on_pointer_down(PointerEventArgs&, Point) override { reset_clip_and_peaks(); return true; }
private:
    double frac(double db) const { return std::clamp((db - min_db) / (max_db - min_db), 0.0, 1.0); }
    Color zone_color(double db) const { return db < low_zone_top_db ? theme.meter_low : db < mid_zone_top_db ? theme.meter_mid : theme.meter_high; }
    Rect segment(const Rect& bar, double f0, double f1) const;
    void draw_channel(DrawingContext& dc, MeterBallistics& ch, const Rect& bar, const Rect& led);
    void draw_scale(DrawingContext& dc, const Rect& area, bool vertical, float scale);
    std::vector<MeterBallistics> ch_;
    std::vector<float> manual_;
};

/// Rotary control. Vertical drag (Shift = fine), wheel, arrows, double-click resets to default.
class Knob final : public ParameterControl {
public:
    explicit Knob(ParameterRange range) : ParameterControl(std::move(range)) {}
    bool bipolar = false;                         // draw the arc from the centre outward (pan, EQ gain)
    double drag_pixels_for_full_range = 200;
    void render(DrawingContext& dc) override;
protected:
    Size preferred_size() const override { return {56, 76}; }
    bool on_pointer_down(PointerEventArgs& e, Point p) override;
    bool on_pointer_move(PointerEventArgs& e, Point p) override;
    bool on_pointer_up(PointerEventArgs& e, Point p) override;
private:
    bool dragging_ = false;
    double drag_norm_ = 0;
    float last_y_ = 0;
};

/// Linear slider / mixer fader, vertical or horizontal, with an optional scale.
class Fader final : public ParameterControl {
public:
    explicit Fader(ParameterRange range) : ParameterControl(std::move(range)) {}
    Orientation orientation = Orientation::Vertical;
    float thumb_length = 24;
    std::vector<std::pair<double, std::string>> scale_marks;
    /// Mixer-style gain fader: -inf..+6 dB with a fader taper, unity at 0 dB.
    static std::unique_ptr<Fader> create_gain_fader();
    void render(DrawingContext& dc) override;
protected:
    Size preferred_size() const override { return orientation == Orientation::Vertical ? Size{64, 160} : Size{160, 36}; }
    bool on_pointer_down(PointerEventArgs& e, Point p) override;
    bool on_pointer_move(PointerEventArgs& e, Point p) override;
    bool on_pointer_up(PointerEventArgs& e, Point p) override;
private:
    bool vertical() const { return orientation == Orientation::Vertical; }
    float bottom_pad() const { return (label.empty() ? 0.f : 13.f) + (show_value ? 13.f : 0.f); }
    void track_extent(float& start, float& end) const;
    float norm_to_along(double n) const;
    double along_to_norm(float along) const;
    float cross() const;
    bool dragging_ = false;
    double drag_norm_ = 0;
    float last_along_ = 0;
};

// ----------------------------------------------------------------------------- waveform data

/// Multi-resolution min/max summary of a sample stream (about 3% of the raw size). Level k holds one (min,max) pair per
/// 64 * 2^k samples, so a waveform view can draw any zoom in O(width) instead of O(samples).
class PeakPyramid {
public:
    static constexpr int kBaseBucketSamples = 64;
    long long sample_count() const { return count_; }
    bool is_complete() const { return complete_; }
    int level_count() const { return static_cast<int>(min_.size()); }
    void append(const float* samples, std::size_t n);   // incremental: recording / streaming decode
    void complete();                                    // flush the partial tail
    /// Fills mins/maxs (same length) for samples [start, end). Columns without data are 0/0.
    void get_peaks(long long start, long long end, float* mins, float* maxs, int count) const;
private:
    void push_bucket(int level, float mn, float mx);
    std::vector<std::vector<float>> min_, max_;
    float pend_min_ = std::numeric_limits<float>::infinity(), pend_max_ = -std::numeric_limits<float>::infinity();
    int pend_count_ = 0;
    long long count_ = 0;
    bool complete_ = false;
};

class IWaveformSource {
public:
    virtual ~IWaveformSource() = default;
    virtual int channel_count() const = 0;
    virtual int sample_rate() const = 0;
    virtual long long sample_count() const = 0;
    virtual void get_peaks(int channel, long long start, long long end, float* mins, float* maxs, int count) const = 0;
    virtual bool supports_raw_samples() const { return false; }
    virtual int read_samples(int /*channel*/, long long /*start*/, float* /*dest*/, int /*n*/) const { return 0; }
};

/// In-memory deinterleaved float PCM with a precomputed peak pyramid per channel.
class MemoryWaveformSource final : public IWaveformSource {
public:
    MemoryWaveformSource(std::vector<std::vector<float>> channels, int sample_rate);
    int channel_count() const override { return static_cast<int>(data_.size()); }
    int sample_rate() const override { return rate_; }
    long long sample_count() const override { return count_; }
    void get_peaks(int channel, long long start, long long end, float* mins, float* maxs, int count) const override;
    bool supports_raw_samples() const override { return true; }
    int read_samples(int channel, long long start, float* dest, int n) const override;
private:
    std::vector<std::vector<float>> data_;
    std::vector<PeakPyramid> pyramids_;
    int rate_;
    long long count_;
};

/// Scrollable/zoomable multi-channel waveform bound to a shared TimeViewport. Draws peak columns (from the pyramid) and
/// switches to sample-accurate lines when zoomed far in. Click = seek, drag = select, Ctrl+wheel = zoom, wheel = scroll.
class WaveformView final : public MediaControl {
public:
    explicit WaveformView(std::shared_ptr<TimeViewport> viewport);
    std::shared_ptr<TimeViewport> viewport;
    std::shared_ptr<IWaveformSource> source;
    double amplitude_scale = 1;
    float channel_gap = 2;
    double playhead_time = 0;
    std::optional<std::pair<double, double>> selection;
    Event<double> seek_requested;
    Event<std::optional<std::pair<double, double>>> selection_changed;
    void render(DrawingContext& dc) override;
protected:
    Size preferred_size() const override { return {400, 120}; }
    void arrange_core(const Rect& r) override;
    bool on_pointer_down(PointerEventArgs& e, Point p) override;
    bool on_pointer_move(PointerEventArgs& e, Point p) override;
    bool on_pointer_up(PointerEventArgs& e, Point p) override;
    bool on_wheel(PointerEventArgs& e, Point p, float notches) override;
private:
    void draw_channels(DrawingContext& dc, const IWaveformSource& src, int width, float height);
    void draw_samples(DrawingContext& dc, const IWaveformSource& src, int ch, double rate, float center, float half, float gain);
    std::vector<float> mins_, maxs_, raw_;
    bool pressed_ = false, dragged_ = false;
    double anchor_time_ = 0;
    float press_x_ = 0;
};

} // namespace iui::media
