// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/media/audio/audio.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace iui::media {

namespace {
constexpr float kPi = 3.14159265358979f;
std::string db_label(double db) {
    char buf[16];
    std::snprintf(buf, sizeof buf, db > 0 ? "+%.0f" : "%.0f", db);
    return buf;
}
} // namespace

// ----------------------------------------------------------------------------- MeterBallistics
bool MeterBallistics::update(double linear_peak, double dt) {
    const double old_level = level_db_, old_peak = peak_db_;
    const bool old_clip = clipped_;
    const double db = linear_peak > 0 ? std::max(20.0 * std::log10(linear_peak), floor_db) : floor_db;

    level_db_ = db >= level_db_ ? db : std::max(db, level_db_ - release_db_per_second * dt);
    if (db >= peak_db_) { peak_db_ = db; hold_ = peak_hold_seconds; }
    else if (hold_ > 0) hold_ -= dt;
    else peak_db_ = std::max(level_db_, peak_db_ - peak_fall_db_per_second * dt);
    if (linear_peak >= clip_threshold) clipped_ = true;

    return std::fabs(level_db_ - old_level) > 0.05 || std::fabs(peak_db_ - old_peak) > 0.05 || clipped_ != old_clip;
}
void MeterBallistics::reset() { level_db_ = peak_db_ = floor_db; hold_ = 0; clipped_ = false; }

// ----------------------------------------------------------------------------- LevelMeter
LevelMeter::LevelMeter(int channels, std::shared_ptr<LevelBridge> b)
    : bridge(std::move(b)), ch_(static_cast<std::size_t>(std::max(1, channels))), manual_(ch_.size(), 0.f) {}

void LevelMeter::set_peak(int channel, float p) {
    if (channel >= 0 && static_cast<std::size_t>(channel) < manual_.size() && p > manual_[static_cast<std::size_t>(channel)]) manual_[static_cast<std::size_t>(channel)] = p;
}
void LevelMeter::reset_clip_and_peaks() { for (auto& c : ch_) { c.reset_clip(); c.reset(); } invalidate_render(); }

Size LevelMeter::preferred_size() const {
    const float scale = show_scale ? 26.f : 0.f, bars = static_cast<float>(ch_.size()) * 10.f + static_cast<float>(ch_.size() - 1) * 2.f;
    return orientation == Orientation::Vertical ? Size{scale + bars, 160} : Size{160, bars + (show_scale ? 14.f : 0.f)};
}

void LevelMeter::tick(double dt) {
    bool changed = false;
    for (std::size_t i = 0; i < ch_.size(); ++i) {
        float raw = bridge && static_cast<int>(i) < bridge->channels() ? bridge->collect(static_cast<int>(i)) : 0.f;
        raw = std::max(raw, manual_[i]);
        manual_[i] = 0.f;
        changed |= ch_[i].update(raw, dt);
    }
    if (changed) invalidate_render();
}

Rect LevelMeter::segment(const Rect& bar, double f0, double f1) const {
    return orientation == Orientation::Vertical
        ? Rect::from_ltrb(bar.x, static_cast<float>(bar.bottom() - f1 * bar.height), bar.right(), static_cast<float>(bar.bottom() - f0 * bar.height))
        : Rect::from_ltrb(static_cast<float>(bar.x + f0 * bar.width), bar.y, static_cast<float>(bar.x + f1 * bar.width), bar.bottom());
}

void LevelMeter::render(DrawingContext& dc) {
    const bool vertical = orientation == Orientation::Vertical;
    const float W = w(), H = h();
    const int n = channels();
    const float scale = show_scale ? (vertical ? 26.f : 14.f) : 0.f;
    constexpr float led = 5, gap = 2, led_gap = 1;
    const Rect area = vertical ? abs(scale, led + led_gap, std::max(0.f, W - scale), std::max(0.f, H - led - led_gap))
                               : abs(0, 0, std::max(0.f, W - led - led_gap), std::max(0.f, H - scale));
    const float lane = ((vertical ? area.width : area.height) - gap * static_cast<float>(n - 1)) / static_cast<float>(n);
    if (lane < 1.f) return;
    for (int i = 0; i < n; ++i) {
        const float off = static_cast<float>(i) * (lane + gap);
        const Rect bar = vertical ? Rect{area.x + off, area.y, lane, area.height} : Rect{area.x, area.y + off, area.width, lane};
        const Rect led_rect = vertical ? abs(bar.x - bounds().x, 0, bar.width, led) : Rect{area.right() + led_gap, bar.y, led, bar.height};
        draw_channel(dc, ch_[static_cast<std::size_t>(i)], bar, led_rect);
    }
    if (show_scale) draw_scale(dc, area, vertical, scale);
}

void LevelMeter::draw_channel(DrawingContext& dc, MeterBallistics& ch, const Rect& bar, const Rect& led) {
    dc.fill_rect(bar, theme.background);
    const double a = std::clamp(low_zone_top_db, min_db, max_db), b = std::clamp(mid_zone_top_db, min_db, max_db);
    const std::array<std::array<double, 2>, 3> ranges{{{min_db, a}, {a, b}, {b, max_db}}};
    const std::array<Color, 3> colors{theme.meter_low, theme.meter_mid, theme.meter_high};
    for (std::size_t i = 0; i < 3; ++i) {
        const double lo = std::max(ranges[i][0], min_db);
        if (ranges[i][1] > lo) dc.fill_rect(segment(bar, frac(lo), frac(ranges[i][1])), with_alpha(colors[i], 0.14f));   // unlit
        const double hi = std::min(ranges[i][1], ch.level_db());
        if (hi > lo) dc.fill_rect(segment(bar, frac(lo), frac(hi)), colors[i]);                                          // lit
    }
    if (show_peak_hold && ch.peak_db() > min_db) {
        const double f = frac(ch.peak_db());
        const Rect mark = orientation == Orientation::Vertical
            ? Rect{bar.x, static_cast<float>(bar.bottom() - f * bar.height) - 1.f, bar.width, 2.f}
            : Rect{static_cast<float>(bar.x + f * bar.width) - 1.f, bar.y, 2.f, bar.height};
        dc.fill_rect(mark, zone_color(ch.peak_db()));
    }
    dc.fill_rect(led, ch.clipped() ? theme.meter_clip : with_alpha(theme.meter_clip, 0.2f));
}

void LevelMeter::draw_scale(DrawingContext& dc, const Rect& area, bool vertical, float scale) {
    static constexpr double kMarks[] = {-60, -48, -36, -24, -18, -12, -6, -3, 0, 6};
    float last = -1e9f;
    const float min_gap = vertical ? 13.f : 26.f, font = std::max(8.f, theme.font_size - 2.f);
    for (double db : kMarks) {
        if (db < min_db || db > max_db) continue;
        const double f = frac(db);
        const float pos = vertical ? static_cast<float>(area.bottom() - f * area.height) : static_cast<float>(area.x + f * area.width);
        if (std::fabs(pos - last) < min_gap) continue;
        last = pos;
        const std::string text = db_label(db);
        if (vertical) {
            dc.line({bounds().x + scale - 3, pos}, {bounds().x + scale, pos}, theme.text_dim);
            draw_text(dc, text, {bounds().x, pos - 6, scale - 5, 12}, theme.text_dim, font, TextAlign::Right);
        } else {
            dc.line({pos, area.bottom()}, {pos, area.bottom() + 2}, theme.text_dim);
            draw_text(dc, text, {pos - 14, area.bottom() + 1, 28, 12}, theme.text_dim, font, TextAlign::Center);
        }
    }
}

// ----------------------------------------------------------------------------- Knob
void Knob::render(DrawingContext& dc) {
    constexpr float start = 0.75f * kPi, sweep = 1.5f * kPi;     // 7:30 o'clock, 270 degrees
    const float W = w();
    const float label_h = label.empty() ? 0.f : 13.f, value_h = show_value ? 13.f : 0.f;
    const float d = std::max(8.f, std::min(W, h() - label_h - value_h) - 4.f);
    const Point c = abs_pt(W * 0.5f, 2.f + d * 0.5f);
    const float r = d * 0.5f - 3.f;
    const double n = normalized();
    const Color accent = enabled() ? theme.accent : theme.text_dim;

    auto arc = [&](float a0, float sw, Color col) {
        if (std::fabs(sw) < 1e-4f) return;
        const float end = a0 + sw;
        PathData p;
        p.move_to(c.x + r * std::cos(a0), c.y + r * std::sin(a0))
         .arc_to(r, r, 0, std::fabs(sw) > kPi, sw > 0, c.x + r * std::cos(end), c.y + r * std::sin(end));
        dc.stroke_path(p.str(), col, {}, 3.f);
    };
    arc(start, sweep, theme.border);
    if (bipolar) arc(start + sweep * 0.5f, static_cast<float>((n - 0.5) * sweep), accent);
    else if (n > 0) arc(start, static_cast<float>(n * sweep), accent);

    const float body = std::max(2.f, r - 5.f);
    dc.fill_ellipse({c.x - body, c.y - body, body * 2, body * 2}, theme.surface_raised);
    const float a = start + static_cast<float>(n * sweep);
    dc.line({c.x + std::cos(a) * body * 0.35f, c.y + std::sin(a) * body * 0.35f}, {c.x + std::cos(a) * (body - 1), c.y + std::sin(a) * (body - 1)}, theme.text, 2.f);

    float y = 2.f + d + 1.f;
    if (show_value) { draw_text(dc, format_value(), abs(0, y, W, value_h), theme.text, theme.font_size - 1, TextAlign::Center); y += value_h; }
    if (label_h > 0) draw_text(dc, label, abs(0, y, W, label_h), theme.text_dim, theme.font_size - 1, TextAlign::Center);
}
bool Knob::on_pointer_down(PointerEventArgs& e, Point p) {
    if (e.button != PointerButton::Left) return false;
    if (e.click_count >= 2) { reset_to_default(); return true; }
    dragging_ = true; drag_norm_ = normalized(); last_y_ = p.y;
    begin_edit();
    return true;
}
bool Knob::on_pointer_move(PointerEventArgs& e, Point p) {
    if (!dragging_) return false;
    const float dy = last_y_ - p.y;
    last_y_ = p.y;
    const double sens = (e.shift ? 0.1 : 1.0) / drag_pixels_for_full_range;
    drag_norm_ = std::clamp(drag_norm_ + dy * sens, 0.0, 1.0);
    set_from_normalized_user(drag_norm_);
    return true;
}
bool Knob::on_pointer_up(PointerEventArgs&, Point) { if (!dragging_) return false; dragging_ = false; end_edit(); return true; }

// ----------------------------------------------------------------------------- Fader
std::unique_ptr<Fader> Fader::create_gain_fader() {
    auto f = std::make_unique<Fader>(ParameterRange(-100, 6, 0, PiecewiseMapping::fader_db()));
    f->value_formatter = [](double v) {
        if (v <= -99.5) return std::string("-\xE2\x88\x9E");
        char buf[24]; std::snprintf(buf, sizeof buf, "%.1f dB", v); return std::string(buf);
    };
    f->scale_marks = {{6, "+6"}, {0, "0"}, {-10, "-10"}, {-20, "-20"}, {-40, "-40"}, {-60, "-60"}};
    return f;
}
void Fader::track_extent(float& s, float& e) const {
    const float half = thumb_length * 0.5f + 2.f;
    s = half;
    e = vertical() ? std::max(s + 1.f, h() - bottom_pad() - half) : std::max(s + 1.f, w() - half);
}
float Fader::norm_to_along(double n) const {
    float s, e; track_extent(s, e);
    return vertical() ? e - static_cast<float>(n) * (e - s) : s + static_cast<float>(n) * (e - s);
}
double Fader::along_to_norm(float along) const {
    float s, e; track_extent(s, e);
    return vertical() ? (e - along) / (e - s) : (along - s) / (e - s);
}
float Fader::cross() const {
    if (!vertical()) return (h() - bottom_pad()) * 0.5f;
    const float marks_w = scale_marks.empty() ? 0.f : 28.f;
    return marks_w + (w() - marks_w) * 0.5f;
}
void Fader::render(DrawingContext& dc) {
    float s, e; track_extent(s, e);
    const float cr = cross();
    const double n = normalized();
    const float thumb = norm_to_along(n);
    const Color fill = enabled() ? theme.accent_dim : theme.border;
    if (vertical()) {
        dc.fill_rect(abs(cr - 2, s, 4, e - s), theme.background, 1, 2);
        dc.fill_rect(abs(cr - 2, thumb, 4, e - thumb), fill, 1, 2);
        for (const auto& [value, text] : scale_marks) {
            const float y = norm_to_along(range().to_normalized(value));
            dc.line(abs_pt(cr - 10, y), abs_pt(cr - 5, y), theme.text_dim);
            draw_text(dc, text, abs(0, y - 6, cr - 13, 12), theme.text_dim, theme.font_size - 2, TextAlign::Right);
        }
        const Rect t = abs(cr - 13, thumb - thumb_length * 0.5f, 26, thumb_length);
        dc.fill_rect(t, theme.surface_raised, 1, 3);
        dc.stroke_rect(t, theme.border, 1, 3);
        dc.line({t.x + 3, t.center_y()}, {t.right() - 3, t.center_y()}, theme.text, 2.f);
    } else {
        dc.fill_rect(abs(s, cr - 2, e - s, 4), theme.background, 1, 2);
        dc.fill_rect(abs(s, cr - 2, thumb - s, 4), fill, 1, 2);
        for (const auto& mark : scale_marks) {
            const float x = norm_to_along(range().to_normalized(mark.first));
            dc.line(abs_pt(x, cr + 8), abs_pt(x, cr + 12), theme.text_dim);
        }
        const Rect t = abs(thumb - thumb_length * 0.5f, cr - 11, thumb_length, 22);
        dc.fill_rect(t, theme.surface_raised, 1, 3);
        dc.stroke_rect(t, theme.border, 1, 3);
        dc.line({t.center_x(), t.y + 3}, {t.center_x(), t.bottom() - 3}, theme.text, 2.f);
    }
    float y0 = h() - bottom_pad();
    if (show_value) { draw_text(dc, format_value(), abs(0, y0, w(), 13), theme.text, theme.font_size - 1, TextAlign::Center); y0 += 13; }
    if (!label.empty()) draw_text(dc, label, abs(0, y0, w(), 13), theme.text_dim, theme.font_size - 1, TextAlign::Center);
}
bool Fader::on_pointer_down(PointerEventArgs& e, Point p) {
    if (e.button != PointerButton::Left) return false;
    if (e.click_count >= 2) { reset_to_default(); return true; }
    const float along = vertical() ? p.y : p.x;
    dragging_ = true; last_along_ = along;
    begin_edit();
    if (std::fabs(along - norm_to_along(normalized())) > thumb_length * 0.5f) {
        drag_norm_ = std::clamp(along_to_norm(along), 0.0, 1.0);       // click on the track: jump there
        set_from_normalized_user(drag_norm_);
    } else {
        drag_norm_ = normalized();
    }
    return true;
}
bool Fader::on_pointer_move(PointerEventArgs& e, Point p) {
    if (!dragging_) return false;
    const float along = vertical() ? p.y : p.x;
    float s, en; track_extent(s, en);
    double delta = static_cast<double>(along - last_along_) / static_cast<double>(en - s);
    last_along_ = along;
    if (vertical()) delta = -delta;
    drag_norm_ = std::clamp(drag_norm_ + delta * (e.shift ? 0.1 : 1.0), 0.0, 1.0);
    set_from_normalized_user(drag_norm_);
    return true;
}
bool Fader::on_pointer_up(PointerEventArgs&, Point) { if (!dragging_) return false; dragging_ = false; end_edit(); return true; }

// ----------------------------------------------------------------------------- PeakPyramid
void PeakPyramid::push_bucket(int level, float mn, float mx) {
    for (;;) {
        if (static_cast<std::size_t>(level) == min_.size()) { min_.emplace_back(); max_.emplace_back(); }
        auto& lm = min_[static_cast<std::size_t>(level)];
        auto& lx = max_[static_cast<std::size_t>(level)];
        lm.push_back(mn); lx.push_back(mx);
        if (lm.size() & 1u) return;
        const std::size_t n = lm.size();
        mn = std::min(lm[n - 2], lm[n - 1]);
        mx = std::max(lx[n - 2], lx[n - 1]);
        ++level;
    }
}
void PeakPyramid::append(const float* samples, std::size_t n) {
    if (complete_) return;
    for (std::size_t i = 0; i < n; ++i) {
        const float s = samples[i];
        if (s < pend_min_) pend_min_ = s;
        if (s > pend_max_) pend_max_ = s;
        if (++pend_count_ == kBaseBucketSamples) {
            push_bucket(0, pend_min_, pend_max_);
            pend_min_ = std::numeric_limits<float>::infinity(); pend_max_ = -std::numeric_limits<float>::infinity(); pend_count_ = 0;
        }
    }
    count_ += static_cast<long long>(n);
}
void PeakPyramid::complete() {
    if (complete_) return;
    if (pend_count_ > 0) {
        push_bucket(0, pend_min_, pend_max_);
        pend_min_ = std::numeric_limits<float>::infinity(); pend_max_ = -std::numeric_limits<float>::infinity(); pend_count_ = 0;
    }
    // Promote lone tail buckets so every level covers the end of the stream.
    for (std::size_t k = 0; k < min_.size(); ++k) {
        const std::size_t n = min_[k].size();
        if ((n & 1u) && n > 1) push_bucket(static_cast<int>(k) + 1, min_[k][n - 1], max_[k][n - 1]);
    }
    complete_ = true;
}
void PeakPyramid::get_peaks(long long start, long long end, float* mins, float* maxs, int count) const {
    if (count <= 0) return;
    if (min_.empty() || end <= start) { std::fill(mins, mins + count, 0.f); std::fill(maxs, maxs + count, 0.f); return; }
    const double spb = static_cast<double>(end - start) / count;
    std::size_t level = 0;
    while (level + 1 < min_.size() && (static_cast<double>(kBaseBucketSamples) * std::pow(2.0, static_cast<double>(level + 1))) <= spb) ++level;
    const long long size = static_cast<long long>(kBaseBucketSamples) << level;
    const auto& lm = min_[level]; const auto& lx = max_[level];
    for (int i = 0; i < count; ++i) {
        const long long s0 = start + static_cast<long long>(i * spb);
        long long s1 = start + static_cast<long long>((i + 1) * spb);
        if (s1 <= s0) s1 = s0 + 1;
        const long long b0 = std::max(0LL, s0 / size);
        const long long b1 = std::min(static_cast<long long>(lm.size()), (s1 + size - 1) / size);
        float mn = std::numeric_limits<float>::infinity(), mx = -std::numeric_limits<float>::infinity();
        for (long long b = b0; b < b1; ++b) { mn = std::min(mn, lm[static_cast<std::size_t>(b)]); mx = std::max(mx, lx[static_cast<std::size_t>(b)]); }
        if (mn > mx) mn = mx = 0.f;
        mins[i] = mn; maxs[i] = mx;
    }
}

// ----------------------------------------------------------------------------- MemoryWaveformSource
MemoryWaveformSource::MemoryWaveformSource(std::vector<std::vector<float>> channels, int rate)
    : data_(std::move(channels)), rate_(rate), count_(0) {
    count_ = data_.empty() ? 0 : static_cast<long long>(data_[0].size());
    pyramids_.resize(data_.size());
    for (std::size_t i = 0; i < data_.size(); ++i) { pyramids_[i].append(data_[i].data(), data_[i].size()); pyramids_[i].complete(); }
}
void MemoryWaveformSource::get_peaks(int channel, long long start, long long end, float* mins, float* maxs, int count) const {
    if (count <= 0) return;
    if (channel < 0 || static_cast<std::size_t>(channel) >= data_.size() || end <= start) { std::fill(mins, mins + count, 0.f); std::fill(maxs, maxs + count, 0.f); return; }
    const double spb = static_cast<double>(end - start) / count;
    if (spb >= PeakPyramid::kBaseBucketSamples) { pyramids_[static_cast<std::size_t>(channel)].get_peaks(start, end, mins, maxs, count); return; }
    const auto& data = data_[static_cast<std::size_t>(channel)];       // fine zoom: scan raw samples (at most 64 per column)
    for (int i = 0; i < count; ++i) {
        const long long s0 = std::max(0LL, start + static_cast<long long>(i * spb));
        long long s1 = std::min(count_, start + static_cast<long long>((i + 1) * spb));
        if (s1 <= s0) s1 = std::min(count_, s0 + 1);
        if (s0 >= count_) { mins[i] = maxs[i] = 0.f; continue; }
        float mn = std::numeric_limits<float>::infinity(), mx = -std::numeric_limits<float>::infinity();
        for (long long s = s0; s < s1; ++s) { mn = std::min(mn, data[static_cast<std::size_t>(s)]); mx = std::max(mx, data[static_cast<std::size_t>(s)]); }
        mins[i] = mn; maxs[i] = mx;
    }
}
int MemoryWaveformSource::read_samples(int channel, long long start, float* dest, int n) const {
    if (channel < 0 || static_cast<std::size_t>(channel) >= data_.size() || start < 0 || start >= count_) return 0;
    const int got = static_cast<int>(std::min<long long>(n, count_ - start));
    std::copy_n(data_[static_cast<std::size_t>(channel)].begin() + start, got, dest);
    return got;
}

// ----------------------------------------------------------------------------- WaveformView
WaveformView::WaveformView(std::shared_ptr<TimeViewport> vp) : viewport(std::move(vp)) {
    viewport->changed.connect([this] { invalidate_render(); });
}
void WaveformView::arrange_core(const Rect& r) { Visual::arrange_core(r); viewport->set_view_width(r.width); }

void WaveformView::render(DrawingContext& dc) {
    const float W = w(), H = h();
    dc.fill_rect(local_rect(), theme.background);
    if (source && source->sample_count() > 0 && W >= 1 && H >= 1) draw_channels(dc, *source, static_cast<int>(W), H);
    if (selection) {
        const float x0 = static_cast<float>(std::clamp(viewport->time_to_x(selection->first), 0.0, static_cast<double>(W)));
        const float x1 = static_cast<float>(std::clamp(viewport->time_to_x(selection->second), 0.0, static_cast<double>(W)));
        if (x1 > x0) dc.fill_rect(abs(x0, 0, x1 - x0, H), theme.selection);
    }
    const float px = static_cast<float>(viewport->time_to_x(playhead_time));
    if (px >= 0 && px <= W) dc.line(abs_pt(px, 0), abs_pt(px, H), theme.playhead, 1.5f);
}

void WaveformView::draw_channels(DrawingContext& dc, const IWaveformSource& src, int width, float height) {
    const double rate = src.sample_rate(), duration = static_cast<double>(src.sample_count()) / rate;
    const int n = src.channel_count();
    const float lane_h = (height - channel_gap * static_cast<float>(n - 1)) / static_cast<float>(n);
    if (lane_h < 2.f) return;
    const int cx0 = static_cast<int>(std::max(0.0, std::floor(viewport->time_to_x(0))));
    const int cx1 = static_cast<int>(std::min(static_cast<double>(width), std::ceil(viewport->time_to_x(duration))));
    const bool raw_mode = src.supports_raw_samples() && viewport->pixels_per_second() / rate >= 2.0;
    const int cols = cx1 - cx0;
    if (!raw_mode && cols <= 0) return;
    if (!raw_mode && static_cast<int>(mins_.size()) < cols) { mins_.assign(static_cast<std::size_t>(cols) + 64, 0.f); maxs_.assign(static_cast<std::size_t>(cols) + 64, 0.f); }
    const long long s0 = std::max(0LL, std::llround(viewport->x_to_time(cx0) * rate));
    const long long s1 = std::min(src.sample_count(), std::llround(viewport->x_to_time(cx1) * rate));
    dc.push_clip(local_rect());
    for (int ch = 0; ch < n; ++ch) {
        const float top = static_cast<float>(ch) * (lane_h + channel_gap), center = top + lane_h * 0.5f, half = lane_h * 0.5f - 1.f;
        const float gain = static_cast<float>(amplitude_scale);
        dc.line(abs_pt(0, center), abs_pt(static_cast<float>(width), center), theme.grid);
        if (raw_mode) { draw_samples(dc, src, ch, rate, center, half, gain); continue; }
        src.get_peaks(ch, s0, s1, mins_.data(), maxs_.data(), cols);
        for (int i = 0; i < cols; ++i) {
            const float mx = std::clamp(maxs_[static_cast<std::size_t>(i)] * gain, -1.f, 1.f), mn = std::clamp(mins_[static_cast<std::size_t>(i)] * gain, -1.f, 1.f);
            float y_top = center - mx * half, y_bot = center - mn * half;
            if (y_bot - y_top < 1.f) { const float mid = (y_top + y_bot) * 0.5f; y_top = mid - 0.5f; y_bot = mid + 0.5f; }
            dc.fill_rect(abs(static_cast<float>(cx0 + i), y_top, 1, y_bot - y_top), theme.waveform_fill);
        }
    }
    dc.pop_clip();
}

void WaveformView::draw_samples(DrawingContext& dc, const IWaveformSource& src, int ch, double rate, float center, float half, float gain) {
    const long long first = std::max(0LL, static_cast<long long>(std::floor(viewport->start() * rate)) - 1);
    const long long last = std::min(src.sample_count(), static_cast<long long>(std::ceil(viewport->end() * rate)) + 1);
    const int count = static_cast<int>(last - first);
    if (count < 2) return;
    if (static_cast<int>(raw_.size()) < count) raw_.assign(static_cast<std::size_t>(count) + 256, 0.f);
    const int got = src.read_samples(ch, first, raw_.data(), count);
    if (got < 2) return;
    const bool dots = viewport->pixels_per_second() / rate >= 8.0;
    float px = 0, py = 0;
    for (int i = 0; i < got; ++i) {
        const float x = static_cast<float>(viewport->time_to_x(static_cast<double>(first + i) / rate));
        const float y = center - std::clamp(raw_[static_cast<std::size_t>(i)] * gain, -1.f, 1.f) * half;
        if (i > 0) dc.line(abs_pt(px, py), abs_pt(x, y), theme.waveform_line, 1.25f);
        if (dots) dc.fill_rect(abs(x - 1.5f, y - 1.5f, 3, 3), theme.waveform_line);
        px = x; py = y;
    }
}

bool WaveformView::on_pointer_down(PointerEventArgs& e, Point p) {
    if (e.button != PointerButton::Left) return false;
    pressed_ = true; dragged_ = false; press_x_ = p.x;
    anchor_time_ = viewport->snap(std::max(0.0, viewport->x_to_time(p.x)));
    return true;
}
bool WaveformView::on_pointer_move(PointerEventArgs&, Point p) {
    if (!pressed_) return false;
    if (!dragged_ && std::fabs(p.x - press_x_) < 3.f) return true;
    dragged_ = true;
    const double t = viewport->snap(std::max(0.0, viewport->x_to_time(p.x)));
    selection = std::make_pair(std::min(anchor_time_, t), std::max(anchor_time_, t));
    invalidate_render();
    selection_changed.emit(selection);
    return true;
}
bool WaveformView::on_pointer_up(PointerEventArgs&, Point) {
    if (!pressed_) return false;
    pressed_ = false;
    if (!dragged_) {
        selection.reset();
        invalidate_render();
        selection_changed.emit(std::nullopt);
        seek_requested.emit(anchor_time_);
    }
    return true;
}
bool WaveformView::on_wheel(PointerEventArgs& e, Point p, float notches) { return viewport->handle_wheel(p.x, notches, e.ctrl); }

} // namespace iui::media
