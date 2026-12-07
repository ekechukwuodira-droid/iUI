// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/media/parameters/parameters.hpp"
#include <algorithm>
#include <cstdio>
#include <stdexcept>

namespace iui::media {

PowerMapping::PowerMapping(double skew) : skew_(skew) { if (!(skew > 0)) throw std::invalid_argument("skew must be > 0"); }

PiecewiseMapping::PiecewiseMapping(std::vector<std::pair<double, double>> pts) {
    if (pts.size() < 2) throw std::invalid_argument("at least two points required");
    if (pts.front().first != 0.0 || pts.back().first != 1.0) throw std::invalid_argument("points must start at 0 and end at 1");
    for (std::size_t i = 0; i < pts.size(); ++i) {
        if (i > 0 && (pts[i].first <= pts[i - 1].first || pts[i].second <= pts[i - 1].second)) throw std::invalid_argument("points must strictly increase");
        n_.push_back(pts[i].first); v_.push_back(pts[i].second);
    }
}
double PiecewiseMapping::interpolate(const std::vector<double>& xs, const std::vector<double>& ys, double x) {
    if (x <= xs.front()) return ys.front();
    if (x >= xs.back()) return ys.back();
    const auto it = std::lower_bound(xs.begin(), xs.end(), x);
    const std::size_t i = static_cast<std::size_t>(it - xs.begin());
    if (xs[i] == x) return ys[i];
    const double f = (x - xs[i - 1]) / (xs[i] - xs[i - 1]);
    return ys[i - 1] + f * (ys[i] - ys[i - 1]);
}
std::shared_ptr<const PiecewiseMapping> PiecewiseMapping::fader_db() {
    static const auto m = std::make_shared<const PiecewiseMapping>(std::vector<std::pair<double, double>>{
        {0.00, -100.0}, {0.08, -60.0}, {0.20, -40.0}, {0.40, -20.0}, {0.55, -10.0}, {0.75, 0.0}, {1.00, 6.0}});
    return m;
}

ParameterRange::ParameterRange(double mn, double mx, double def, std::shared_ptr<const IValueMapping> m, double step)
    : min_(mn), max_(mx), default_(0), step_(step), mapping_(m ? std::move(m) : std::make_shared<LinearMapping>()) {
    if (!(mx > mn)) throw std::invalid_argument("max must be greater than min");
    if (mapping_->is_logarithmic() && mn <= 0) throw std::invalid_argument("logarithmic ranges need min > 0");
    default_ = constrain(def);
}
double ParameterRange::constrain(double v) const {
    if (std::isnan(v)) return default_;
    v = std::clamp(v, min_, max_);
    if (step_ > 0) v = min_ + std::round((v - min_) / step_) * step_;
    return std::clamp(v, min_, max_);
}
double ParameterRange::to_normalized(double v) const { return std::clamp(mapping_->to_normalized(std::clamp(v, min_, max_), min_, max_), 0.0, 1.0); }
double ParameterRange::from_normalized(double n) const { return constrain(mapping_->from_normalized(std::clamp(n, 0.0, 1.0), min_, max_)); }

// ----------------------------------------------------------------------------- ParameterControl
ParameterControl::ParameterControl(ParameterRange r) : range_(std::move(r)), value_(range_.default_value()) {}

void ParameterControl::set_value(double v) {
    const double c = range_.constrain(v);
    if (c == value_) return;
    value_ = c;
    invalidate_render();
}
void ParameterControl::begin_edit() { if (!editing_) { editing_ = true; edit_started.emit(); } }
void ParameterControl::end_edit() { if (editing_) { editing_ = false; edit_ended.emit(); } }
void ParameterControl::set_from_user(double v) {
    const double c = range_.constrain(v);
    if (c == value_) return;
    value_ = c;
    invalidate_render();
    value_changed.emit(c);
}
void ParameterControl::reset_to_default() { begin_edit(); set_from_user(range_.default_value()); end_edit(); }

std::string ParameterControl::format_value() const {
    if (value_formatter) return value_formatter(value_);
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.3g", value_);
    return buf;
}

void ParameterControl::nudge(int dir, bool fine, bool coarse) {
    begin_edit();
    if (range_.step() > 0) set_from_user(value_ + dir * range_.step() * (coarse ? 10.0 : 1.0));
    else set_from_normalized_user(normalized() + dir * (coarse ? 0.1 : fine ? 0.002 : 0.02));
    end_edit();
}
bool ParameterControl::on_wheel(PointerEventArgs& e, Point, float notches) {
    if (notches == 0.f) return false;
    nudge(notches > 0 ? 1 : -1, e.shift, false);
    return true;
}
bool ParameterControl::on_key_down(KeyEventArgs& e) {
    switch (e.key) {
        case Keys::Up: case Keys::Right: nudge(+1, e.shift, false); return true;
        case Keys::Down: case Keys::Left: nudge(-1, e.shift, false); return true;
        case Keys::PageUp: nudge(+1, false, true); return true;
        case Keys::PageDown: nudge(-1, false, true); return true;
        case Keys::Home: begin_edit(); set_from_user(range_.min()); end_edit(); return true;
        case Keys::End: begin_edit(); set_from_user(range_.max()); end_edit(); return true;
        default: return false;
    }
}

} // namespace iui::media
