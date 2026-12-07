// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/media/time/time.hpp"
#include <algorithm>
#include <cstdio>

namespace iui::media {

namespace {
std::string fmt(const char* f, long long a, long long b = 0, long long c = 0, long long d = 0) {
    char buf[64];
    std::snprintf(buf, sizeof buf, f, a, b, c, d);
    return buf;
}
} // namespace

// ----------------------------------------------------------------------------- Timecode
std::string Timecode::format(double seconds, const FrameRate& rate) {
    const bool negative = seconds < 0;
    if (negative) seconds = -seconds;
    long long frames = rate.seconds_to_frames(seconds);
    const int nominal = rate.nominal();
    const bool drop = rate.drop_frame && nominal % 30 == 0;
    if (drop) {
        const int drop_frames = nominal / 15;                          // 2 @29.97, 4 @59.94
        const long long per10 = nominal * 600LL - drop_frames * 9LL;
        const long long per_min = nominal * 60LL - drop_frames;
        const long long d = frames / per10, m = frames % per10;
        frames += drop_frames * 9LL * d + (m > drop_frames ? drop_frames * ((m - drop_frames) / per_min) : 0LL);
    }
    const long long ff = frames % nominal, total = frames / nominal;
    std::string s = fmt("%02lld:%02lld:%02lld", total / 3600, (total / 60) % 60, total % 60) + (drop ? ";" : ":") + fmt("%02lld", ff);
    return negative ? "-" + s : s;
}

std::string Timecode::format_clock(double seconds, int decimals) {
    const bool negative = seconds < 0;
    if (negative) seconds = -seconds;
    decimals = std::clamp(decimals, 0, 6);
    long long scale = 1;
    for (int i = 0; i < decimals; ++i) scale *= 10;
    const long long units = std::llround(seconds * static_cast<double>(scale));
    const long long total = units / scale, frac = units % scale;
    const long long h = total / 3600, m = (total / 60) % 60, s = total % 60;
    std::string core = h > 0 ? fmt("%lld:%02lld:%02lld", h, m, s) : fmt("%lld:%02lld", m, s);
    if (decimals > 0) {
        std::string f = std::to_string(frac);
        core += "." + std::string(static_cast<std::size_t>(decimals) - f.size(), '0') + f;
    }
    return negative ? "-" + core : core;
}

// ----------------------------------------------------------------------------- TimeViewport
void TimeViewport::apply(double start, double pps, bool force) {
    pps = std::clamp(pps, min_pixels_per_second, max_pixels_per_second);
    const double duration = width_ / pps;
    const double max_start = std::max(min_time_, max_time_ - duration);
    start = std::clamp(start, min_time_, max_start);
    if (!force && start == start_ && pps == pps_) return;
    start_ = start; pps_ = pps;
    changed.emit();
}
void TimeViewport::set_scroll_limits(double mn, double mx) { min_time_ = mn; max_time_ = std::max(mx, mn); apply(start_, pps_, false); }
void TimeViewport::set_view_width(double px) {
    const double w = std::max(1.0, px);
    if (w == width_) return;
    width_ = w;
    apply(start_, pps_, true);
}
void TimeViewport::zoom_at(double factor, double anchor_x) {
    if (!(factor > 0)) return;
    const double t = x_to_time(anchor_x), np = std::clamp(pps_ * factor, min_pixels_per_second, max_pixels_per_second);
    apply(t - anchor_x / np, np, false);
}
void TimeViewport::set_scale(double pps, double anchor_x) {
    const double t = x_to_time(anchor_x), np = std::clamp(pps, min_pixels_per_second, max_pixels_per_second);
    apply(t - anchor_x / np, np, false);
}
void TimeViewport::ensure_visible(double t, double margin) {
    const double dur = visible_duration();
    if (t < start_ || t > end() - dur * margin) apply(t - dur * margin, pps_, false);
}
void TimeViewport::fit_range(double a, double b, double padding) {
    double dur = b - a;
    if (!(dur > 0)) dur = 1;
    const double pps = std::clamp(width_ / (dur * (1 + 2 * padding)), min_pixels_per_second, max_pixels_per_second);
    apply((a + b) * 0.5 - (width_ / pps) * 0.5, pps, false);
}
void TimeViewport::set_snap_points(std::vector<double> pts) { std::sort(pts.begin(), pts.end()); snap_points_ = std::move(pts); }
double TimeViewport::snap(double t, double threshold_px, bool use_grid) const {
    double best_d = threshold_px / pps_, best = t;
    if (!snap_points_.empty()) {
        const auto it = std::lower_bound(snap_points_.begin(), snap_points_.end(), t);
        const std::ptrdiff_t i = it - snap_points_.begin();
        for (std::ptrdiff_t k = i - 1; k <= i; ++k) {
            if (k < 0 || k >= static_cast<std::ptrdiff_t>(snap_points_.size())) continue;
            const double d = std::fabs(snap_points_[static_cast<std::size_t>(k)] - t);
            if (d < best_d) { best_d = d; best = snap_points_[static_cast<std::size_t>(k)]; }
        }
    }
    if (use_grid && grid_seconds > 0) {
        const double g = std::round(t / grid_seconds) * grid_seconds;
        if (std::fabs(g - t) < best_d) best = g;
    }
    return best;
}
bool TimeViewport::handle_wheel(float x, float notches, bool ctrl) {
    if (notches == 0.f) return false;
    if (ctrl) zoom_at(std::pow(1.25, static_cast<double>(notches)), x);
    else scroll_by_pixels(-static_cast<double>(notches) * width_ * 0.1);
    return true;
}

// ----------------------------------------------------------------------------- PlaybackClock
PlaybackClock::PlaybackClock()
    : PlaybackClock([] { return static_cast<std::int64_t>(std::chrono::steady_clock::now().time_since_epoch().count()); },
                    static_cast<double>(std::chrono::steady_clock::period::den) / std::chrono::steady_clock::period::num) {}
PlaybackClock::PlaybackClock(NowFn now, double tps) : now_(std::move(now)), tps_(tps) { anchor_ticks_ = now_(); }
void PlaybackClock::report(double engine_pos, bool playing, double rate) {
    const std::int64_t now = now_();
    const bool state_changed = playing != playing_ || rate != rate_;
    const double predicted = position_at(now), error = engine_pos - predicted;
    anchor_position_ = (state_changed || !playing || std::fabs(error) > jump_threshold_seconds) ? engine_pos : predicted + error * correction;
    anchor_ticks_ = now; playing_ = playing; rate_ = rate;
}
double PlaybackClock::position_at(std::int64_t now) const {
    return playing_ ? anchor_position_ + static_cast<double>(now - anchor_ticks_) / tps_ * rate_ : anchor_position_;
}

// ----------------------------------------------------------------------------- TimeRuler
namespace {
constexpr double kSteps[] = {0.001, 0.002, 0.005, 0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1, 2, 5, 10, 15, 30, 60, 120, 300, 600, 900, 1800, 3600};
constexpr int kSubs[] = {5, 4, 5, 5, 4, 5, 5, 4, 5, 5, 4, 5, 5, 3, 3, 6, 4, 5, 5, 3, 3, 6};
constexpr int kStepCount = static_cast<int>(sizeof kSteps / sizeof kSteps[0]);
} // namespace

TimeRuler::TimeRuler(std::shared_ptr<TimeViewport> vp) : viewport(std::move(vp)) {
    viewport->changed.connect([this] { invalidate_render(); });
}

double TimeRuler::choose_major_step(double pps, double min_px, int& subdivisions) {
    for (int i = 0; i < kStepCount; ++i)
        if (kSteps[i] * pps >= min_px) { subdivisions = kSubs[i]; return kSteps[i]; }
    subdivisions = kSubs[kStepCount - 1];
    return kSteps[kStepCount - 1];
}

void TimeRuler::arrange_core(const Rect& r) { Visual::arrange_core(r); viewport->set_view_width(r.width); }

void TimeRuler::render(DrawingContext& dc) {
    const float W = w(), H = h();
    dc.fill_rect(local_rect(), theme.surface);
    if (loop_end_ > loop_start_) {
        const float x0 = static_cast<float>(std::clamp(viewport->time_to_x(loop_start_), 0.0, static_cast<double>(W)));
        const float x1 = static_cast<float>(std::clamp(viewport->time_to_x(loop_end_), 0.0, static_cast<double>(W)));
        if (x1 > x0) dc.fill_rect(abs(x0, 0, x1 - x0, H), loop_enabled_ ? theme.selection : with_alpha(theme.selection, 0.1f));
    }
    const double pps = viewport->pixels_per_second();
    int subs = 5;
    const double major = choose_major_step(pps, min_label_spacing, subs), minor = major / subs;
    const double t0 = viewport->start(), t1 = viewport->end();
    const int decimals = major >= 1.0 ? 0 : static_cast<int>(std::ceil(-std::log10(major) - 1e-9));

    if (minor * pps >= 6.0) {
        const long long k0 = static_cast<long long>(std::floor(t0 / minor)), k1 = static_cast<long long>(std::ceil(t1 / minor));
        const Color minor_color = with_alpha(theme.text_dim, 0.45f);
        for (long long k = k0; k <= k1; ++k) {
            if (k % subs == 0) continue;
            const float x = static_cast<float>(viewport->time_to_x(static_cast<double>(k) * minor));
            dc.line(abs_pt(x, H * 0.72f), abs_pt(x, H), minor_color);
        }
    }
    const long long m0 = static_cast<long long>(std::floor(t0 / major)), m1 = static_cast<long long>(std::ceil(t1 / major));
    const float font = std::max(8.f, theme.font_size - 1.f);
    for (long long k = m0; k <= m1; ++k) {
        const double t = static_cast<double>(k) * major;
        const float x = static_cast<float>(viewport->time_to_x(t));
        dc.line(abs_pt(x, H * 0.45f), abs_pt(x, H), theme.text_dim);
        draw_text(dc, Timecode::format_clock(t, decimals), abs(x + 3, 0, 90, H * 0.55f), theme.text, font);
    }
    dc.line(abs_pt(0, H - 0.5f), abs_pt(W, H - 0.5f), theme.border);

    const float px = static_cast<float>(viewport->time_to_x(playhead_));
    if (px >= -6 && px <= W + 6) {
        dc.line(abs_pt(px, 0), abs_pt(px, H), theme.playhead, 1.5f);
        PathData tri; tri.polygon({abs_pt(px - 5, 0), abs_pt(px + 5, 0), abs_pt(px, 8)});
        dc.fill_path(tri.str(), theme.playhead);
    }
}

void TimeRuler::seek_to_x(float x) {
    double t = std::max(viewport->min_time(), viewport->x_to_time(x));
    if (frame_rate) t = frame_rate->snap_to_frame(t);
    playhead_ = t;                       // optimistic; the host confirms via set_playhead_time
    invalidate_render();
    seek_requested.emit(t);
}
bool TimeRuler::on_pointer_down(PointerEventArgs& e, Point p) {
    if (e.button != PointerButton::Left) return false;
    scrubbing_ = true;
    scrub_started.emit();
    seek_to_x(p.x);
    return true;
}
bool TimeRuler::on_pointer_move(PointerEventArgs&, Point p) { if (!scrubbing_) return false; seek_to_x(p.x); return true; }
bool TimeRuler::on_pointer_up(PointerEventArgs&, Point) { if (!scrubbing_) return false; scrubbing_ = false; scrub_ended.emit(); return true; }
bool TimeRuler::on_wheel(PointerEventArgs& e, Point p, float notches) { return viewport->handle_wheel(p.x, notches, e.ctrl); }

} // namespace iui::media
