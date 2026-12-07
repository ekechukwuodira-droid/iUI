// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <compare>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include "iui/core/base/event.hpp"
#include "iui/core/controls/basic/basic.hpp"
#include "iui/core/styling/theme/theme.hpp"

namespace iui {

/// Calendar date value (Gregorian proleptic, year/month/day).
struct CalendarDate {
    int year = 2025;
    int month = 1;
    int day = 1;

    static bool is_leap_year(int y);
    static int days_in_month(int y, int m);
    static CalendarDate today();
    CalendarDate normalized() const;
    CalendarDate add_months(int delta) const;
    /// 0 = Sunday .. 6 = Saturday.
    int day_of_week() const;
    std::string format(std::string_view fmt = "yyyy-MM-dd") const;

    auto operator<=>(const CalendarDate&) const = default;
};

/// Time-of-day value within [00:00:00, 23:59:59].
struct TimeOfDay {
    int hours = 0;
    int minutes = 0;
    int seconds = 0;

    int total_seconds() const { return hours * 3600 + minutes * 60 + seconds; }
    static TimeOfDay from_seconds(int total);
    static TimeOfDay now();
    std::string format() const;

    auto operator<=>(const TimeOfDay& o) const { return total_seconds() <=> o.total_seconds(); }
    bool operator==(const TimeOfDay& o) const { return total_seconds() == o.total_seconds(); }
};

/// Monthly calendar control with month navigation and date selection.
class Calendar : public Control {
public:
    Calendar();

    CalendarDate display_date() const { return display_date_; }
    void set_display_date(CalendarDate date);

    std::optional<CalendarDate> selected_date() const { return selected_date_; }
    Event<> selected_date_changed;

    void select_date(CalendarDate date);
    void move_month(int delta);

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    CalendarDate display_date_;
    std::optional<CalendarDate> selected_date_;
};

/// Date picker control wrapping a Calendar model.
class DatePicker : public Control {
public:
    DatePicker();

    std::optional<CalendarDate> selected_date() const { return calendar_.selected_date(); }
    void set_selected_date(std::optional<CalendarDate> date);

    CalendarDate display_date() const { return calendar_.display_date(); }
    void set_display_date(CalendarDate date) { calendar_.set_display_date(date); invalidate_render(); }

    Calendar& calendar() { return calendar_; }
    std::string date_format = "yyyy-MM-dd";
    Event<> selected_date_changed;

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;
    virtual std::string display_text() const;

private:
    Calendar calendar_;
};

/// Date picker showing placeholder text when no date is selected.
class CalendarDatePicker : public DatePicker {
public:
    std::string placeholder_text = "Select a date";

protected:
    std::string display_text() const override;
};

/// Clamped time-of-day selector with Up/Down stepping.
class TimePicker : public Control {
public:
    TimePicker();

    TimeOfDay selected_time() const { return selected_time_; }
    TimeOfDay minimum{0, 0, 0};
    TimeOfDay maximum{23, 59, 59};
    Event<> selected_time_changed;

    void set_time(TimeOfDay value);
    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    TimeOfDay selected_time_;
};

/// Basic ARGB color picker control.
class ColorPicker : public Control {
public:
    ColorPicker();

    std::uint32_t color() const { return color_; }
    Event<> color_changed;

    void set_color(std::uint32_t value);
    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    std::uint32_t color_ = 0xFF0078D4;
};

} // namespace iui
