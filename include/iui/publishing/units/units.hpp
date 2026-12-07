// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "iui/core/base/event.hpp"
#include "iui/core/controls/basic/basic.hpp"
#include "iui/core/controls/range/range.hpp"
#include "iui/core/controls/text/text_box.hpp"

namespace iui::publishing {

enum class Unit { Millimeter, Centimeter, Meter, Inch, Point, Pica, Pixel };

/// Length conversions (base unit: millimetre; pixels at 96 DPI) and arithmetic length expression parser.
struct UnitConverter {
    static double per_millimeter(Unit u);
    static double from_mm(double mm, Unit u) { return mm * per_millimeter(u); }
    static double to_mm(double value, Unit u) { return value / per_millimeter(u); }
    static double convert(double value, Unit from, Unit to) { return from_mm(to_mm(value, from), to); }
    static std::string suffix(Unit u);
    static bool try_parse_suffix(std::string_view s, Unit& out);
    /// Parses expressions like "10mm + 1in", "2*(3+4)", "72 pt". Result in millimetres.
    static bool try_parse(std::string_view text, Unit default_unit, double& out_mm);
};

/// Up/down half of a UnitSpinBox.
class SpinArrowButton final : public Button {
public:
    explicit SpinArrowButton(bool up);
    bool is_up() const { return up_; }
    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    bool up_ = true;
};

/// Unit-aware numeric spin box storing value in millimetres, accepting expressions with units, arrow stepping, and Tab cycling.
class UnitSpinBox final : public Visual {
public:
    UnitSpinBox();

    TextBox& text_box() { return *text_box_; }
    SpinArrowButton& up_button() { return *up_; }
    SpinArrowButton& down_button() { return *down_; }

    float field_width() const { return text_box_->width(); }
    void set_field_width(float w) { text_box_->set_width(w); }

    std::string label;
    int decimals = 3;
    double step_size = 1.0;
    double minimum_mm = -std::numeric_limits<double>::infinity();
    double maximum_mm = std::numeric_limits<double>::infinity();
    std::optional<std::string> suffix;
    std::vector<double> presets;

    Unit display_unit() const { return unit_; }
    void set_display_unit(Unit u);
    double value_mm() const { return value_mm_; }
    void set_value_mm(double mm) { set_value_impl(mm, false); }
    double display_value() const { return UnitConverter::from_mm(value_mm_, unit_); }

    Event<double> value_changed;
    Event<> tab_focused;

    void step(double steps);
    bool commit();
    std::string format_value() const;
    void focus_text();

    static void link_tab_cycle(std::vector<UnitSpinBox*> boxes);
    const std::vector<UnitSpinBox*>& tab_group() const { return tab_group_; }

private:
    void set_value_impl(double mm, bool raise);
    void sync_text();

    StackPanel* row_ = nullptr;
    TextBox* text_box_ = nullptr;
    SpinArrowButton* up_ = nullptr;
    SpinArrowButton* down_ = nullptr;
    double value_mm_ = 0.0;
    Unit unit_ = Unit::Millimeter;
    bool syncing_ = false;
    std::vector<UnitSpinBox*> tab_group_;
};

} // namespace iui::publishing
