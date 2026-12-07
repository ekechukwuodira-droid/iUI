// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/controls/pickers/pickers.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>

namespace iui {

namespace {

std::tm local_now() {
    std::time_t t = std::time(nullptr);
    std::tm out{};
#if defined(_MSC_VER)
    localtime_s(&out, &t);
#else
    localtime_r(&t, &out);
#endif
    return out;
}

} // namespace

// ====================================================================== CalendarDate

bool CalendarDate::is_leap_year(int y) {
    return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

int CalendarDate::days_in_month(int y, int m) {
    static constexpr int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    m = std::clamp(m, 1, 12);
    if (m == 2 && is_leap_year(y)) return 29;
    return kDays[m - 1];
}

CalendarDate CalendarDate::today() {
    auto tm = local_now();
    return {tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday};
}

CalendarDate CalendarDate::normalized() const {
    int y = std::clamp(year, 1, 9999);
    int m = std::clamp(month, 1, 12);
    int d = std::clamp(day, 1, days_in_month(y, m));
    return {y, m, d};
}

CalendarDate CalendarDate::add_months(int delta) const {
    int total = (year * 12 + (month - 1)) + delta;
    int y = total / 12;
    int m0 = total % 12;
    if (m0 < 0) { m0 += 12; --y; }
    int m = m0 + 1;
    int d = std::min(day, days_in_month(y, m));
    return {y, m, d};
}

int CalendarDate::day_of_week() const {
    // Sakamoto's algorithm: 0 = Sunday .. 6 = Saturday.
    static constexpr int t[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    int y = year - (month < 3 ? 1 : 0);
    return (y + y / 4 - y / 100 + y / 400 + t[std::clamp(month, 1, 12) - 1] + day) % 7;
}

std::string CalendarDate::format(std::string_view fmt) const {
    auto n = normalized();
    char buf[32];
    if (fmt == "MM/dd/yyyy") {
        std::snprintf(buf, sizeof(buf), "%02d/%02d/%04d", n.month, n.day, n.year);
    } else if (fmt == "dd/MM/yyyy") {
        std::snprintf(buf, sizeof(buf), "%02d/%02d/%04d", n.day, n.month, n.year);
    } else {
        std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d", n.year, n.month, n.day);
    }
    return buf;
}

// ====================================================================== TimeOfDay

TimeOfDay TimeOfDay::from_seconds(int total) {
    total = std::clamp(total, 0, 23 * 3600 + 59 * 60 + 59);
    return {total / 3600, (total % 3600) / 60, total % 60};
}

TimeOfDay TimeOfDay::now() {
    auto tm = local_now();
    return {tm.tm_hour, tm.tm_min, tm.tm_sec};
}

std::string TimeOfDay::format() const {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", hours, minutes, seconds);
    return buf;
}

// ====================================================================== Calendar

Calendar::Calendar() : display_date_(CalendarDate::today()) {
    set_focusable(true);
    pointer_pressed.connect([this](PointerEventArgs& e) {
        if (e.button != PointerButton::Left || !bounds().contains(e.position)) return;
        float header_h = 28.0f;
        float ly = e.position.y - bounds().y;
        float lx = e.position.x - bounds().x;
        if (ly < header_h) {
            if (lx < 28.0f) { move_month(-1); e.handled = true; }
            else if (lx > bounds().width - 28.0f) { move_month(1); e.handled = true; }
            return;
        }
        float sub_h = 20.0f;
        if (ly < header_h + sub_h) return;
        float cell_w = bounds().width / 7.0f;
        float cell_h = (bounds().height - header_h - sub_h) / 6.0f;
        if (cell_w <= 0.0f || cell_h <= 0.0f) return;
        int col = static_cast<int>(lx / cell_w);
        int row = static_cast<int>((ly - header_h - sub_h) / cell_h);
        int first_dow = CalendarDate{display_date_.year, display_date_.month, 1}.day_of_week();
        int day = row * 7 + col - first_dow + 1;
        int max_day = CalendarDate::days_in_month(display_date_.year, display_date_.month);
        if (day >= 1 && day <= max_day) {
            select_date({display_date_.year, display_date_.month, day});
            e.handled = true;
        }
    });
}

void Calendar::set_display_date(CalendarDate date) {
    display_date_ = date.normalized();
    invalidate_render();
}

void Calendar::select_date(CalendarDate date) {
    selected_date_ = date.normalized();
    display_date_ = *selected_date_;
    selected_date_changed.emit();
    invalidate_render();
}

void Calendar::move_month(int delta) {
    display_date_ = display_date_.add_months(delta);
    invalidate_render();
}

Size Calendar::measure_core(Size) {
    return {std::isnan(width()) ? 224.0f : width(), std::isnan(height()) ? 216.0f : height()};
}

void Calendar::render(DrawingContext& dc) {
    dc.box(bounds(), ProTheme::white, ProTheme::border, ProTheme::kRadius);
    float header_h = 28.0f;
    static const char* kMonths[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    char title[32];
    std::snprintf(title, sizeof(title), "%s %04d", kMonths[std::clamp(display_date_.month, 1, 12) - 1], display_date_.year);
    dc.text_in_box({bounds().x + 4.0f, bounds().y, 24.0f, header_h}, "<", ProTheme::text, 12.0f, 4.0f);
    dc.text_in_box({bounds().x + 28.0f, bounds().y, std::max(0.0f, bounds().width - 56.0f), header_h}, title, ProTheme::text, 12.5f, 4.0f);
    dc.text_in_box({bounds().right() - 28.0f, bounds().y, 24.0f, header_h}, ">", ProTheme::text, 12.0f, 4.0f);

    static const char* kDays[7] = {"S", "M", "T", "W", "T", "F", "S"};
    float cell_w = bounds().width / 7.0f;
    float sub_h = 20.0f;
    for (int d = 0; d < 7; ++d) {
        dc.text_in_box({bounds().x + d * cell_w, bounds().y + header_h, cell_w, sub_h}, kDays[d], ProTheme::subtle_text, 10.5f, 4.0f);
    }

    int first_dow = CalendarDate{display_date_.year, display_date_.month, 1}.day_of_week();
    int max_day = CalendarDate::days_in_month(display_date_.year, display_date_.month);
    float cell_h = std::max(16.0f, (bounds().height - header_h - sub_h) / 6.0f);
    for (int day = 1; day <= max_day; ++day) {
        int slot = first_dow + day - 1;
        int r = slot / 7;
        int c = slot % 7;
        Rect cr{bounds().x + c * cell_w + 2.0f, bounds().y + header_h + sub_h + r * cell_h + 1.0f,
                std::max(0.0f, cell_w - 4.0f), std::max(0.0f, cell_h - 2.0f)};
        CalendarDate cur{display_date_.year, display_date_.month, day};
        bool sel = selected_date_.has_value() && *selected_date_ == cur;
        if (sel) dc.fill_rect(cr, ProTheme::accent, 1.0f, ProTheme::kRadius);
        dc.text_in_box(cr, std::to_string(day), sel ? ProTheme::white : ProTheme::text, 11.5f, 4.0f);
    }
}

// ====================================================================== DatePicker / CalendarDatePicker

DatePicker::DatePicker() {
    calendar_.selected_date_changed.connect([this]() {
        selected_date_changed.emit();
        invalidate_render();
    });
    set_focusable(true);
    key_down.connect([this](KeyEventArgs& e) {
        if (e.key == Keys::Enter) {
            calendar_.select_date(calendar_.display_date());
            e.handled = true;
        }
    });
}

void DatePicker::set_selected_date(std::optional<CalendarDate> date) {
    if (date.has_value()) calendar_.select_date(*date);
}

Size DatePicker::measure_core(Size) {
    return {std::isnan(width()) ? 160.0f : width(), std::isnan(height()) ? 28.0f : height()};
}

std::string DatePicker::display_text() const {
    return selected_date().has_value() ? selected_date()->format(date_format) : "";
}

void DatePicker::render(DrawingContext& dc) {
    dc.box(bounds(), ProTheme::white, is_focused() ? ProTheme::accent : ProTheme::border, ProTheme::kRadius);
    auto txt = display_text();
    std::uint32_t col = selected_date().has_value() ? ProTheme::text : ProTheme::subtle_text;
    dc.text_in_box(bounds(), txt, col, 12.5f, 8.0f);
}

std::string CalendarDatePicker::display_text() const {
    return selected_date().has_value() ? selected_date()->format(date_format) : placeholder_text;
}

// ====================================================================== TimePicker

TimePicker::TimePicker() : selected_time_(TimeOfDay::now()) {
    set_focusable(true);
    key_down.connect([this](KeyEventArgs& e) {
        if (e.key == Keys::Up) { set_time(TimeOfDay::from_seconds(selected_time_.total_seconds() + 60)); e.handled = true; }
        else if (e.key == Keys::Down) { set_time(TimeOfDay::from_seconds(selected_time_.total_seconds() - 60)); e.handled = true; }
    });
}

void TimePicker::set_time(TimeOfDay value) {
    TimeOfDay v = value < minimum ? minimum : (value > maximum ? maximum : value);
    if (v == selected_time_) return;
    selected_time_ = v;
    selected_time_changed.emit();
    invalidate_render();
}

Size TimePicker::measure_core(Size) {
    return {std::isnan(width()) ? 120.0f : width(), std::isnan(height()) ? 28.0f : height()};
}

void TimePicker::render(DrawingContext& dc) {
    dc.box(bounds(), ProTheme::white, is_focused() ? ProTheme::accent : ProTheme::border, ProTheme::kRadius);
    dc.text_in_box(bounds(), selected_time_.format(), ProTheme::text, 12.5f, 8.0f);
}

// ====================================================================== ColorPicker

ColorPicker::ColorPicker() {
    set_focusable(true);
}

void ColorPicker::set_color(std::uint32_t value) {
    if (color_ == value) return;
    color_ = value;
    color_changed.emit();
    invalidate_render();
}

Size ColorPicker::measure_core(Size) {
    return {std::isnan(width()) ? 140.0f : width(), std::isnan(height()) ? 28.0f : height()};
}

void ColorPicker::render(DrawingContext& dc) {
    dc.box(bounds(), ProTheme::white, is_focused() ? ProTheme::accent : ProTheme::border, ProTheme::kRadius);
    Rect swatch{bounds().x + 4.0f, bounds().y + 4.0f, 20.0f, std::max(0.0f, bounds().height - 8.0f)};
    dc.fill_rect(swatch, color_, 1.0f, 2.0f);
    dc.stroke_rect(swatch, ProTheme::border, 1.0f, 2.0f);
    char hex[16];
    std::snprintf(hex, sizeof(hex), "#%06X", color_ & 0x00FFFFFFu);
    dc.text_in_box({swatch.right() + 6.0f, bounds().y, std::max(0.0f, bounds().width - 34.0f), bounds().height},
                   hex, ProTheme::text, 12.0f, 0.0f);
}

} // namespace iui
