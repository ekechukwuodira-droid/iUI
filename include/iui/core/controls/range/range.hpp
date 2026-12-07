// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <algorithm>
#include "iui/core/base/event.hpp"
#include "iui/core/controls/basic/basic.hpp"

namespace iui {

/// Base class for controls representing a bounded scalar value (ProgressBar, Slider).
class RangeBase : public Control {
public:
    double minimum() const { return min_; }
    void set_minimum(double v) { min_ = std::min(v, max_); set_value(value_); }
    double maximum() const { return max_; }
    void set_maximum(double v) { max_ = std::max(v, min_); set_value(value_); }
    double value() const { return value_; }
    void set_value(double v);

    Event<> value_changed;

private:
    double min_ = 0.0;
    double max_ = 100.0;
    double value_ = 0.0;
};

class ProgressBar final : public RangeBase {
public:
    ProgressBar() { set_focusable(false); }
    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;
};

class Slider final : public RangeBase {
public:
    Slider();

    double small_change = 1.0;
    double large_change = 10.0;
    bool is_direction_reversed = false;
    bool is_vertical = false;

    void increase_small() { set_value(value() + small_change); }
    void decrease_small() { set_value(value() - small_change); }
    void increase_large() { set_value(value() + large_change); }
    void decrease_large() { set_value(value() - large_change); }

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    void apply_pointer(PointerEventArgs& e);
    bool dragging_ = false;
};

} // namespace iui
