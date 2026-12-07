// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "iui/media/base/types.hpp"

namespace iui::media {

/// Maps a parameter value to a 0..1 control position and back (dB tapers, log frequency...).
class IValueMapping {
public:
    virtual ~IValueMapping() = default;
    virtual double to_normalized(double v, double min, double max) const = 0;
    virtual double from_normalized(double n, double min, double max) const = 0;
    virtual bool is_logarithmic() const { return false; }
};

class LinearMapping final : public IValueMapping {
public:
    double to_normalized(double v, double min, double max) const override { return (v - min) / (max - min); }
    double from_normalized(double n, double min, double max) const override { return min + n * (max - min); }
};

/// Logarithmic mapping for frequency-like parameters. Requires min > 0.
class LogMapping final : public IValueMapping {
public:
    double to_normalized(double v, double min, double max) const override { return std::log(v / min) / std::log(max / min); }
    double from_normalized(double n, double min, double max) const override { return min * std::pow(max / min, n); }
    bool is_logarithmic() const override { return true; }
};

/// Power-law skew; skew > 1 gives more resolution at the low end.
class PowerMapping final : public IValueMapping {
public:
    explicit PowerMapping(double skew);
    double to_normalized(double v, double min, double max) const override { return std::pow((v - min) / (max - min), 1.0 / skew_); }
    double from_normalized(double n, double min, double max) const override { return min + (max - min) * std::pow(n, skew_); }
private:
    double skew_;
};

/// Piecewise-linear taper from (normalized, value) points; both must strictly increase.
class PiecewiseMapping final : public IValueMapping {
public:
    explicit PiecewiseMapping(std::vector<std::pair<double, double>> points);
    double to_normalized(double v, double, double) const override { return interpolate(v_, n_, v); }
    double from_normalized(double n, double, double) const override { return interpolate(n_, v_, n); }
    /// Typical mixer fader: -100 dB (shown as -inf) to +6 dB, unity at 75% travel.
    static std::shared_ptr<const PiecewiseMapping> fader_db();
private:
    static double interpolate(const std::vector<double>& xs, const std::vector<double>& ys, double x);
    std::vector<double> n_, v_;
};

class ParameterRange {
public:
    ParameterRange(double min, double max, double default_value, std::shared_ptr<const IValueMapping> mapping = nullptr, double step = 0);
    double min() const { return min_; }
    double max() const { return max_; }
    double default_value() const { return default_; }
    double step() const { return step_; }
    double constrain(double v) const;
    double to_normalized(double v) const;
    double from_normalized(double n) const;
private:
    double min_, max_, default_, step_;
    std::shared_ptr<const IValueMapping> mapping_;
};

/// Shared behaviour for knobs, faders and sliders: range/mapping, user edits with begin/end grouping (so the host's
/// undo service can coalesce a drag), wheel, keyboard and double-click reset. Programmatic set_value() never raises
/// value_changed, which prevents feedback loops with the engine.
class ParameterControl : public MediaControl {
public:
    explicit ParameterControl(ParameterRange range);
    const ParameterRange& range() const { return range_; }
    void set_range(ParameterRange r) { range_ = std::move(r); value_ = range_.constrain(value_); invalidate_render(); }
    double value() const { return value_; }
    void set_value(double v);                    // engine -> UI, no event
    double normalized() const { return range_.to_normalized(value_); }
    std::string label;
    bool show_value = true;
    std::function<std::string(double)> value_formatter;

    Event<double> value_changed;                 // user -> engine
    Event<> edit_started, edit_ended;

protected:
    void begin_edit();
    void end_edit();
    void set_from_user(double v);
    void set_from_normalized_user(double n) { set_from_user(range_.from_normalized(n)); }
    void reset_to_default();
    std::string format_value() const;
    bool on_wheel(PointerEventArgs& e, Point p, float notches) override;
    bool on_key_down(KeyEventArgs& e) override;

private:
    void nudge(int direction, bool fine, bool coarse);
    ParameterRange range_;
    double value_;
    bool editing_ = false;
};

} // namespace iui::media
