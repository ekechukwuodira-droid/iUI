// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/publishing/units/units.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include "iui/core/rendering/icons/icons.hpp"
#include "iui/core/styling/theme/theme.hpp"
#include "iui/core/window/window.hpp"

namespace iui::publishing {

double UnitConverter::per_millimeter(Unit u) {
    switch (u) {
        case Unit::Millimeter: return 1.0;
        case Unit::Centimeter: return 0.1;
        case Unit::Meter: return 0.001;
        case Unit::Inch: return 1.0 / 25.4;
        case Unit::Point: return 72.0 / 25.4;
        case Unit::Pica: return 6.0 / 25.4;
        case Unit::Pixel: return 96.0 / 25.4;
    }
    return 1.0;
}

std::string UnitConverter::suffix(Unit u) {
    switch (u) {
        case Unit::Millimeter: return "mm";
        case Unit::Centimeter: return "cm";
        case Unit::Meter: return "m";
        case Unit::Inch: return "in";
        case Unit::Point: return "pt";
        case Unit::Pica: return "pc";
        case Unit::Pixel: return "px";
    }
    return {};
}

bool UnitConverter::try_parse_suffix(std::string_view s, Unit& out) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
    std::string lo(s.size(), '\0');
    for (std::size_t i = 0; i < s.size(); ++i) lo[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(s[i])));
    if (lo == "mm") { out = Unit::Millimeter; return true; }
    if (lo == "cm") { out = Unit::Centimeter; return true; }
    if (lo == "m") { out = Unit::Meter; return true; }
    if (lo == "in" || lo == "\"" || lo == "inch" || lo == "inches") { out = Unit::Inch; return true; }
    if (lo == "pt") { out = Unit::Point; return true; }
    if (lo == "pc") { out = Unit::Pica; return true; }
    if (lo == "px") { out = Unit::Pixel; return true; }
    out = Unit::Millimeter;
    return false;
}

namespace {
struct Quantity { double value = 0.0; bool is_length = false; };

struct UnitExprParser {
    std::string_view s;
    std::size_t i = 0;
    Unit unit;

    bool at_end() const { return i >= s.size(); }
    void skip_space() { while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i; }
    Quantity norm(Quantity q) const { return q.is_length ? q : Quantity{UnitConverter::to_mm(q.value, unit), true}; }

    Quantity expression() {
        Quantity a = term();
        for (;;) {
            skip_space();
            if (at_end() || (s[i] != '+' && s[i] != '-')) return a;
            char op = s[i++];
            Quantity b = term();
            if (a.is_length || b.is_length) { a = norm(a); b = norm(b); }
            a = {op == '+' ? (a.value + b.value) : (a.value - b.value), a.is_length};
        }
    }

    Quantity term() {
        Quantity a = factor();
        for (;;) {
            skip_space();
            if (at_end() || (s[i] != '*' && s[i] != '/')) return a;
            char op = s[i++];
            Quantity b = factor();
            if (op == '*') a = {a.value * b.value, a.is_length || b.is_length};
            else {
                if (std::fabs(b.value) < 1e-15) throw std::runtime_error("div0");
                a = (a.is_length && b.is_length) ? Quantity{a.value / b.value, false} : Quantity{a.value / b.value, a.is_length};
            }
        }
    }

    Quantity factor() {
        skip_space();
        if (at_end()) throw std::runtime_error("eof");
        if (s[i] == '-') { ++i; Quantity f = factor(); f.value = -f.value; return f; }
        if (s[i] == '+') { ++i; return factor(); }
        if (s[i] == '(') {
            ++i;
            Quantity e = expression();
            skip_space();
            if (at_end() || s[i] != ')') throw std::runtime_error("paren");
            ++i;
            return parse_suffix(e);
        }
        std::size_t start = i;
        while (i < s.size() && (std::isdigit(static_cast<unsigned char>(s[i])) || s[i] == '.' || s[i] == ',')) ++i;
        if (i == start) throw std::runtime_error("num");
        std::string num(s.substr(start, i - start));
        for (char& c : num) if (c == ',') c = '.';
        char* end = nullptr;
        double v = std::strtod(num.c_str(), &end);
        if (!end || end != num.c_str() + num.size()) throw std::runtime_error("badnum");
        return parse_suffix({v, false});
    }

    Quantity parse_suffix(Quantity q) {
        skip_space();
        std::size_t start = i;
        while (i < s.size() && (std::isalpha(static_cast<unsigned char>(s[i])) || s[i] == '"')) ++i;
        if (i == start) return q;
        Unit u{};
        if (!UnitConverter::try_parse_suffix(s.substr(start, i - start), u)) throw std::runtime_error("unit");
        if (q.is_length) throw std::runtime_error("double unit");
        return {UnitConverter::to_mm(q.value, u), true};
    }
};
} // namespace

bool UnitConverter::try_parse(std::string_view text, Unit default_unit, double& out_mm) {
    out_mm = 0.0;
    UnitExprParser p{text, 0, default_unit};
    p.skip_space();
    if (p.at_end()) return false;
    try {
        Quantity v = p.expression();
        p.skip_space();
        if (!p.at_end() || !std::isfinite(v.value)) return false;
        out_mm = v.is_length ? v.value : to_mm(v.value, default_unit);
        return true;
    } catch (...) {
        return false;
    }
}

// ----------------------------------------------------------------------------- SpinArrowButton

SpinArrowButton::SpinArrowButton(bool up) : up_(up) {
    set_focusable(false);
}

Size SpinArrowButton::measure_core(Size) {
    return {is_nan(width()) ? 14.f : width(), is_nan(height()) ? 11.f : height()};
}

void SpinArrowButton::render(DrawingContext& dc) {
    Rect b{bounds().x + 1.f, bounds().y, std::max(0.f, bounds().width - 1.f), bounds().height};
    if (is_pressed() || is_pointer_over()) dc.fill_rect(b, is_pressed() ? ProTheme::accent_light : ProTheme::hover, 1.f, 2.f);
    float sz = std::max(4.f, std::min(b.width, b.height + 4.f) - 5.f);
    Icons::draw(dc, up_ ? "chevron-up" : "chevron-down",
                {b.x + (b.width - sz) * 0.5f, b.y + (b.height - sz) * 0.5f, sz, sz},
                enabled() ? ProTheme::text : ProTheme::subtle_text);
}

// ----------------------------------------------------------------------------- UnitSpinBox

UnitSpinBox::UnitSpinBox() {
    row_ = add_child(std::make_unique<StackPanel>(StackPanel::Orientation::Horizontal, 0.f));
    auto tb = std::make_unique<TextBox>();
    tb->set_width(84.f); tb->set_height(22.f); tb->select_all_on_focus = true;
    text_box_ = row_->add_child(std::move(tb));

    auto arrows = std::make_unique<StackPanel>(StackPanel::Orientation::Vertical, 0.f);
    auto u = std::make_unique<SpinArrowButton>(true); u->set_width(14.f); u->set_height(11.f);
    auto d = std::make_unique<SpinArrowButton>(false); d->set_width(14.f); d->set_height(11.f);
    up_ = arrows->add_child(std::move(u));
    down_ = arrows->add_child(std::move(d));
    row_->add_child(std::move(arrows));

    up_->clicked.connect([this] { step(+1.0); });
    down_->clicked.connect([this] { step(-1.0); });
    text_box_->key_down.connect([this](KeyEventArgs& e) {
        if (e.key == Keys::Enter) { commit(); e.handled = true; }
        else if (e.key == Keys::Up) { commit(); step(e.shift ? 10.0 : 1.0); e.handled = true; }
        else if (e.key == Keys::Down) { commit(); step(e.shift ? -10.0 : -1.0); e.handled = true; }
        else if (e.key == Keys::Escape) { sync_text(); e.handled = true; }
        else if (e.key == Keys::Tab && !e.ctrl && !e.alt && tab_group_.size() > 1) {
            commit();
            auto it = std::find(tab_group_.begin(), tab_group_.end(), this);
            int idx = it == tab_group_.end() ? 0 : static_cast<int>(it - tab_group_.begin());
            int n = static_cast<int>(tab_group_.size());
            UnitSpinBox* next = tab_group_[static_cast<std::size_t>((idx + (e.shift ? n - 1 : 1)) % n)];
            if (next) next->focus_text();
            e.handled = true;
        }
    });
    text_box_->lost_focus.connect([this] { commit(); });
    pointer_wheel.connect([this](PointerEventArgs& e) {
        if (e.wheel_delta != 0) { step(e.wheel_delta > 0 ? 1.0 : -1.0); e.handled = true; }
    });
    sync_text();
}

void UnitSpinBox::set_display_unit(Unit u) {
    if (unit_ == u) return;
    unit_ = u;
    sync_text();
}

void UnitSpinBox::set_value_impl(double mm, bool raise) {
    mm = std::clamp(mm, minimum_mm, maximum_mm);
    bool changed = std::fabs(mm - value_mm_) > 1e-9;
    value_mm_ = mm;
    sync_text();
    if (changed && raise) value_changed.emit(mm);
}

void UnitSpinBox::step(double steps) {
    double next_disp = std::round(display_value() / step_size) * step_size + steps * step_size;
    set_value_impl(UnitConverter::to_mm(next_disp, unit_), true);
}

bool UnitSpinBox::commit() {
    if (syncing_) return true;
    std::string text = text_box_->text();
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) text.pop_back();
    if (suffix && !suffix->empty() && text.size() >= suffix->size() &&
        text.compare(text.size() - suffix->size(), suffix->size(), *suffix) == 0) {
        text.resize(text.size() - suffix->size());
    }
    double mm = 0.0;
    if (UnitConverter::try_parse(text, unit_, mm)) { set_value_impl(mm, true); return true; }
    sync_text();
    return false;
}

std::string UnitSpinBox::format_value() const {
    double v = display_value();
    if (std::fabs(v) < 1e-12) v = 0.0;
    char fmt[16], buf[64];
    std::snprintf(fmt, sizeof fmt, "%%.%df", std::max(0, decimals));
    std::snprintf(buf, sizeof buf, fmt, v);
    std::string num(buf);
    if (num.find('.') != std::string::npos) {
        while (!num.empty() && num.back() == '0') num.pop_back();
        if (!num.empty() && num.back() == '.') num.pop_back();
    }
    if (suffix.has_value()) return suffix->empty() ? num : (num + *suffix);
    return num + " " + UnitConverter::suffix(unit_);
}

void UnitSpinBox::sync_text() {
    syncing_ = true;
    text_box_->set_text(format_value());
    syncing_ = false;
}

void UnitSpinBox::link_tab_cycle(std::vector<UnitSpinBox*> boxes) {
    for (UnitSpinBox* b : boxes) if (b) b->tab_group_ = boxes;
}

void UnitSpinBox::focus_text() {
    if (Window* w = window()) w->input().focus.set_focus(text_box_);
    text_box_->select_all();
    tab_focused.emit();
}

} // namespace iui::publishing
