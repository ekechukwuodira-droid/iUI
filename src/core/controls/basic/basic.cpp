// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/controls/basic/basic.hpp"
#include <algorithm>
#include <cmath>
#include <mutex>
#include <unordered_map>

namespace iui {

// ----------------------------------------------------------------------------- ContentControl

void ContentControl::set_content_impl(std::unique_ptr<Visual> child) {
    if (content_) {
        remove_child(content_);
        content_ = nullptr;
    }
    if (child) {
        content_ = add_child(std::move(child));
    }
    invalidate_measure();
}

std::unique_ptr<Visual> ContentControl::take_content() {
    if (!content_) return nullptr;
    Visual* c = content_;
    content_ = nullptr;
    return remove_child(c);
}

Size ContentControl::measure_core(Size available) {
    if (!content_) return {is_nan(width()) ? 0.f : width(), is_nan(height()) ? 0.f : height()};
    content_->measure(available);
    return content_->desired_size();
}

void ContentControl::arrange_core(const Rect& r) {
    if (content_) content_->arrange(r);
}

// ----------------------------------------------------------------------------- Border

Size Border::measure_core(Size available) {
    auto p = padding();
    float pad_h = p.horizontal() + border_thickness() * 2.f;
    float pad_v = p.vertical() + border_thickness() * 2.f;
    Size inner{
        is_finite(available.width) ? std::max(0.f, available.width - pad_h) : available.width,
        is_finite(available.height) ? std::max(0.f, available.height - pad_v) : available.height
    };
    if (!content()) return {pad_h, pad_v};
    content()->measure(inner);
    Size d = content()->desired_size();
    return {d.width + pad_h, d.height + pad_v};
}

void Border::arrange_core(const Rect& r) {
    if (!content()) return;
    auto p = padding();
    float bt = border_thickness();
    Rect inner{
        r.x + p.left + bt,
        r.y + p.top + bt,
        std::max(0.f, r.width - p.horizontal() - bt * 2.f),
        std::max(0.f, r.height - p.vertical() - bt * 2.f)
    };
    content()->arrange(inner);
}

void Border::render(DrawingContext& dc) {
    if (background() >> 24) dc.fill_rect(bounds(), background(), 1.f, corner_radius());
    if ((border_brush() >> 24) && border_thickness() > 0.f)
        dc.stroke_rect(bounds(), border_brush(), border_thickness(), corner_radius());
}

// ----------------------------------------------------------------------------- Button

Button::Button(std::string text) : text_(std::move(text)) {
    set_focusable(true);
    set_padding({9.f, 4.f, 9.f, 4.f});
    pointer_pressed.connect([this](PointerEventArgs& e) {
        if (enabled() && e.is_primary()) {
            pressed_ = true;
            invalidate_render();
            e.handled = true;
        }
    });
    pointer_released.connect([this](PointerEventArgs& e) {
        if (enabled() && e.is_primary()) {
            bool fire = pressed_;
            pressed_ = false;
            invalidate_render();
            if (fire) perform_click();
            e.handled = true;
        }
    });
    key_down.connect([this](KeyEventArgs& e) {
        if (enabled() && (e.key == Keys::Enter || e.key == Keys::Space)) {
            perform_click();
            e.handled = true;
        }
    });
}

void Button::set_text(std::string t) {
    if (text_ == t) return;
    text_ = std::move(t);
    text_changed.emit();
    invalidate_measure();
}

void Button::perform_click() {
    if (!enabled()) return;
    clicked.emit();
    if (command && command->can_execute(command_parameter)) {
        command->execute(command_parameter);
    }
}

Size Button::measure_core(Size available) {
    if (content()) return ContentControl::measure_core(available);
    TextLayoutOptions opts{font_family(), font_size(), font_weight(), font_style(), TextAlignment::Center, kNaN, false};
    float w = text_.empty() ? 0.f : TextLayoutEngine::measure_width(text_, opts);
    float h = std::max(1.f, font_size()) * 1.25f;
    return {w + padding().horizontal() + 4.f, std::max(26.f, h + padding().vertical() + 2.f)};
}

void Button::render(DrawingContext& dc) {
    auto st = accent_ ? ButtonColors::accent_state(enabled(), pressed_, is_pointer_over())
                      : ButtonColors::for_state(enabled(), pressed_, is_pointer_over(), is_checked_visual());
    dc.box(bounds(), st.background, st.border, corner_radius() > 0.f ? corner_radius() : UiMetrics::kCornerRadius);
    if (!content() && !text_.empty()) {
        dc.text_in_box(bounds(), text_, st.foreground, font_size(), padding().left, true,
                       static_cast<float>(font_weight()), font_family());
    }
}

// ----------------------------------------------------------------------------- ToggleButton

ToggleButton::ToggleButton(std::string text) : Button(std::move(text)) {
    clicked.connect([this] { toggle(); });
}

void ToggleButton::set_checked(bool v) {
    if (checked_ == v) return;
    checked_ = v;
    if (checked_) checked.emit();
    else unchecked.emit();
    checked_changed.emit();
    invalidate_render();
}

// ----------------------------------------------------------------------------- CheckBox

CheckBox::CheckBox(std::string label) : ToggleButton(std::move(label)) {
    checked_changed.connect([this] {
        if (!is_three_state) state_ = is_checked();
    });
}

void CheckBox::cycle_state() {
    if (!is_three_state) { toggle(); return; }
    if (state_.has_value() && !*state_) state_ = true;
    else if (state_.has_value() && *state_) state_ = std::nullopt;
    else state_ = false;
    set_checked(state_.value_or(false));
    invalidate_render();
}

Size CheckBox::measure_core(Size) {
    TextLayoutOptions opts{font_family(), 13.f, FontWeight::Normal, FontStyle::Normal, TextAlignment::Left, kNaN, false};
    float t = text().empty() ? 0.f : TextLayoutEngine::measure_width(text(), opts);
    return {std::ceil(t) + (t > 0.f ? 28.f : 18.f), 22.f};
}

void CheckBox::render(DrawingContext& dc) {
    Rect cb = bounds();
    Rect box{cb.x + 2.f, cb.y + std::max(0.f, (cb.height - 14.f) * 0.5f), 14.f, 14.f};
    bool on = state_.has_value() && *state_;
    bool mixed = !state_.has_value();
    if (on || mixed) {
        dc.fill_rect(box, enabled() ? 0xFF0067C0u : 0xFF9AA0A6u, 1.f, 2.5f);
    } else {
        dc.box(box, 0xFFFFFFFFu, enabled() ? 0xFF8A929Bu : 0xFFC9CFD6u, 2.5f);
    }
    if (on) dc.stroke_path("M 3.5 7.5 L 6 10 L 10.5 4.5", 0xFFFFFFFFu, Matrix::translation(box.x, box.y), 1.8f, false, true);
    if (mixed) dc.fill_rect({box.x + 3.f, box.y + 6.f, 8.f, 2.f}, 0xFFFFFFFFu);
    if (!text().empty()) {
        dc.text_in_box({cb.x + 22.f, cb.y, std::max(0.f, cb.width - 22.f), cb.height},
                       text(), enabled() ? 0xFF202124u : 0xFF9AA0A6u, 12.5f, 0.f);
    }
}

// ----------------------------------------------------------------------------- RadioButton

namespace {
std::mutex g_radio_mutex;
std::unordered_map<std::string, RadioButton*> g_radio_groups;
} // namespace

RadioButton::RadioButton(std::string label, std::string group)
    : ToggleButton(std::move(label)), group_name(std::move(group)) {
    checked.connect([this] {
        if (group_name.empty()) return;
        RadioButton* prev = nullptr;
        {
            std::lock_guard<std::mutex> lock(g_radio_mutex);
            auto it = g_radio_groups.find(group_name);
            if (it != g_radio_groups.end() && it->second != this) prev = it->second;
            g_radio_groups[group_name] = this;
        }
        if (prev) prev->set_checked(false);
    });
}

RadioButton::~RadioButton() {
    std::lock_guard<std::mutex> lock(g_radio_mutex);
    for (auto it = g_radio_groups.begin(); it != g_radio_groups.end();) {
        if (it->second == this) it = g_radio_groups.erase(it);
        else ++it;
    }
}

void RadioButton::render(DrawingContext& dc) {
    Rect cb = bounds();
    Rect circle{cb.x + 2.f, cb.y + std::max(0.f, (cb.height - 14.f) * 0.5f), 14.f, 14.f};
    dc.fill_ellipse(circle, 0xFFFFFFFFu);
    dc.stroke_ellipse(circle, is_checked() ? 0xFF0067C0u : 0xFF8A929Bu, is_checked() ? 2.f : 1.f);
    if (is_checked()) dc.fill_ellipse({circle.x + 4.f, circle.y + 4.f, 6.f, 6.f}, 0xFF0067C0u);
    if (!text().empty()) {
        dc.text_in_box({cb.x + 22.f, cb.y, std::max(0.f, cb.width - 22.f), cb.height},
                       text(), enabled() ? 0xFF202124u : 0xFF9AA0A6u, 12.5f, 0.f);
    }
}

// ----------------------------------------------------------------------------- Expander

Expander::Expander(std::string h) : header(std::move(h)) {
    pointer_pressed.connect([this](PointerEventArgs& e) {
        if (enabled() && e.is_primary() && e.position.y <= bounds().y + 24.f) {
            toggle();
            e.handled = true;
        }
    });
}

void Expander::set_expanded(bool v) {
    if (expanded_ == v) return;
    expanded_ = v;
    if (content()) content()->set_visible(expanded_);
    expanded_changed.emit();
    invalidate_measure();
}

Size Expander::measure_core(Size available) {
    float hdr_h = 24.f;
    if (!expanded_ || !content()) return {is_finite(available.width) ? available.width : 120.f, hdr_h};
    Size inner{available.width, is_finite(available.height) ? std::max(0.f, available.height - hdr_h) : available.height};
    content()->measure(inner);
    Size d = content()->desired_size();
    return {std::max(d.width, 120.f), hdr_h + d.height};
}

void Expander::arrange_core(const Rect& r) {
    if (expanded_ && content()) {
        content()->arrange({r.x, r.y + 24.f, r.width, std::max(0.f, r.height - 24.f)});
    }
}

void Expander::render(DrawingContext& dc) {
    Rect hdr{bounds().x, bounds().y, bounds().width, 24.f};
    dc.text_in_box(hdr, (expanded_ ? "v " : "> ") + header, 0xFF202124u, 13.f, 4.f, false, 600.f);
}

// ----------------------------------------------------------------------------- Label

Label::Label(std::string text) : text_(std::move(text)) { set_focusable(false); }

Size Label::measure_core(Size) {
    TextLayoutOptions opts{font_family(), font_size(), font_weight(), font_style(), TextAlignment::Left, kNaN, false};
    float w = text_.empty() ? 0.f : TextLayoutEngine::measure_width(text_, opts);
    float h = std::max(1.f, font_size()) * 1.25f;
    return {w + padding().horizontal(), h + padding().vertical()};
}

void Label::render(DrawingContext& dc) {
    if (!text_.empty()) {
        dc.text_in_box(bounds(), text_, foreground(), font_size(), padding().left, false,
                       static_cast<float>(font_weight()), font_family());
    }
}

// ----------------------------------------------------------------------------- ImageVisual

Size ImageVisual::measure_core(Size available) {
    float w = !is_nan(width()) ? width() : (is_finite(available.width) ? available.width : 0.f);
    float h = !is_nan(height()) ? height() : (is_finite(available.height) ? available.height : 0.f);
    return {std::max(0.f, w), std::max(0.f, h)};
}

void ImageVisual::render(DrawingContext& dc) {
    if (!source_.empty()) dc.image(source_, bounds(), {}, opacity(), stretch_);
}

// ----------------------------------------------------------------------------- Separator

Size Separator::measure_core(Size available) {
    if (orientation == Orientation::Horizontal)
        return {is_finite(available.width) ? available.width : 10.f, 1.f};
    return {1.f, is_finite(available.height) ? available.height : 10.f};
}

void Separator::render(DrawingContext& dc) {
    Color c = (border_brush() >> 24) ? border_brush() : 0xFFD5D9DEu;
    dc.fill_rect(bounds(), c);
}

// ----------------------------------------------------------------------------- ToggleSwitch

ToggleSwitch::ToggleSwitch(std::string h) : header(std::move(h)) {}

Size ToggleSwitch::measure_core(Size) {
    float hw = header.empty() ? 0.f : TextLayoutEngine::measure_width(header, {font_family(), 13.f}) + 8.f;
    return {44.f + hw, 24.f};
}

void ToggleSwitch::render(DrawingContext& dc) {
    Rect b = bounds();
    Color bg = is_checked() ? 0xFF0078D4u : 0xFF777777u;
    float ty = b.y + std::max(0.f, (b.height - 20.f) * 0.5f);
    dc.fill_rect({b.x, ty, 40.f, 20.f}, bg, 1.f, 10.f);
    float kx = is_checked() ? b.x + 24.f : b.x + 4.f;
    dc.fill_ellipse({kx, ty + 4.f, 12.f, 12.f}, 0xFFFFFFFFu);
    std::string lbl = header.empty() ? (is_checked() ? on_content : off_content) : header;
    if (!lbl.empty()) dc.text_in_box({b.x + 48.f, b.y, std::max(0.f, b.width - 48.f), b.height}, lbl, 0xFF202124u, 13.f, 0.f);
}

// ----------------------------------------------------------------------------- RatingControl

RatingControl::RatingControl() {
    set_focusable(true);
    key_down.connect([this](KeyEventArgs& e) {
        if (is_read_only) return;
        if (e.key == Keys::Left) { set_value(value_ - 1); e.handled = true; }
        else if (e.key == Keys::Right) { set_value(value_ + 1); e.handled = true; }
    });
    pointer_pressed.connect([this](PointerEventArgs& e) {
        if (is_read_only || !enabled() || !e.is_primary() || bounds().width <= 0.f || max_rating <= 0) return;
        float rel = (e.position.x - bounds().x) / bounds().width;
        set_value(static_cast<int>(std::ceil(rel * static_cast<float>(max_rating))));
        e.handled = true;
    });
}

void RatingControl::set_value(int v) {
    int c = std::clamp(v, 0, std::max(0, max_rating));
    if (value_ == c) return;
    value_ = c;
    value_changed.emit();
    invalidate_render();
}

Size RatingControl::measure_core(Size) {
    return {static_cast<float>(std::max(1, max_rating)) * 20.f, 24.f};
}

void RatingControl::render(DrawingContext& dc) {
    std::string stars;
    for (int i = 0; i < max_rating; ++i) stars += (i < value_) ? "\xE2\x98\x85" : "\xE2\x98\x86";
    dc.text(bounds(), stars, 0xFFFFB900u, 18.f, 400.f);
}

} // namespace iui
