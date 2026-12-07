// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/controls/text/text_box.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace iui {

TextBox::TextBox() {
    set_focusable(true);
    set_cursor(StandardCursor::IBeam);

    text_input.connect([this](TextInputEventArgs& e) {
        if (is_read_only) return;
        if (e.is_composition) { update_composition(e.text); e.handled = true; return; }
        commit_composition();
        insert_text(e.text);
        e.handled = true;
    });

    key_down.connect([this](KeyEventArgs& e) {
        if (e.ctrl && e.key == Keys::A) { select_all(); e.handled = true; return; }
        if (e.ctrl && e.key == Keys::C) { copy(); e.handled = true; return; }
        if (e.ctrl && e.key == Keys::X) { cut(); e.handled = true; return; }
        if (e.ctrl && e.key == Keys::V) { paste(); e.handled = true; return; }
        if (e.ctrl && e.key == Keys::Z) { undo(); e.handled = true; return; }
        if (e.ctrl && e.key == Keys::Y) { redo(); e.handled = true; return; }
        switch (e.key) {
            case Keys::Left:
                move_caret_to(e.ctrl ? word_boundary_left(caret_) : prev_grapheme(caret_), e.shift);
                break;
            case Keys::Right:
                move_caret_to(e.ctrl ? word_boundary_right(caret_) : next_grapheme(caret_), e.shift);
                break;
            case Keys::Home: move_caret_to(0, e.shift); break;
            case Keys::End: move_caret_to(static_cast<int>(text_.size()), e.shift); break;
            case Keys::Back: if (!is_read_only) backspace(); break;
            case Keys::Delete: if (!is_read_only) delete_forward(); break;
            case Keys::Enter:
                if (accepts_return && !is_read_only) insert_text("\n");
                else return;
                break;
            case Keys::Tab:
                if (accepts_tab && !is_read_only) insert_text("\t");
                else return;
                break;
            default: return;
        }
        e.handled = true;
    });

    pointer_pressed.connect([this](PointerEventArgs& e) {
        if (!enabled() || !e.is_primary()) return;
        bool focus_click = focused_by_press_;
        focused_by_press_ = false;
        input_capture_requested.emit();
        e.handled = true;
        drag_anchor_ = -1;
        if (e.click_count >= 3 || (focus_click && select_all_on_focus && e.click_count == 1)) {
            caret_ = static_cast<int>(text_.size());
            select(0, static_cast<int>(text_.size()));
            return;
        }
        int p = hit_index(e.position);
        if (e.click_count == 2) {
            auto [a, b] = word_at(p);
            caret_ = b;
            select(a, b - a);
            return;
        }
        move_caret_to(p, e.shift);
        drag_anchor_ = (e.shift && sel_length_ > 0) ? (sel_start_ == caret_ ? sel_start_ + sel_length_ : sel_start_) : p;
    });

    pointer_moved.connect([this](PointerEventArgs& e) {
        if (drag_anchor_ < 0 || !has_flag(e.buttons, PointerButtons::Left)) return;
        int i = hit_index(e.position);
        caret_ = i;
        sel_start_ = std::min(drag_anchor_, i);
        sel_length_ = std::abs(i - drag_anchor_);
        selection_changed.emit();
        invalidate_render();
        e.handled = true;
    });

    pointer_released.connect([this](PointerEventArgs&) { drag_anchor_ = -1; });

    got_focus.connect([this] {
        focused_by_press_ = true;
        reset_caret_blink();
        if (select_all_on_focus) {
            caret_ = static_cast<int>(text_.size());
            select(0, static_cast<int>(text_.size()));
        }
        invalidate_render();
    });

    lost_focus.connect([this] {
        focused_by_press_ = false;
        drag_anchor_ = -1;
        invalidate_render();
    });
}

void TextBox::reset_caret_blink() {
    blink_time_ = 0.0;
    caret_visible_ = true;
}

void TextBox::tick(double dt) {
    blink_time_ += std::min(dt, 0.1);
    const bool on = std::fmod(blink_time_, 1.06) < 0.53;
    if (on != caret_visible_) {
        caret_visible_ = on;
        invalidate_render();
    }
}

void TextBox::set_text(std::string value) {
    if (text_ == value) return;
    text_ = std::move(value);
    int len = static_cast<int>(text_.size());
    caret_ = std::clamp(caret_, 0, len);
    sel_start_ = std::clamp(sel_start_, 0, len);
    sel_length_ = std::clamp(sel_length_, 0, len - sel_start_);
    text_changed.emit();
    invalidate_measure();
    invalidate_render();
}

std::string TextBox::selected_text() const {
    if (sel_length_ <= 0 || sel_start_ < 0 || sel_start_ + sel_length_ > static_cast<int>(text_.size())) return {};
    return text_.substr(static_cast<std::size_t>(sel_start_), static_cast<std::size_t>(sel_length_));
}

TextLayoutOptions TextBox::text_style(bool multiline) {
    return {"Segoe UI", 12.f, FontWeight::Normal, FontStyle::Normal, TextAlignment::Left, kNaN, multiline};
}

Point TextBox::text_origin() const {
    if (accepts_return) return {bounds().x + kTextPadding, bounds().y + 4.f};
    float lh = TextMeasurement::line_metrics(text_style().to_style()).line_height;
    return {bounds().x + kTextPadding, bounds().y + std::max(0.f, std::round((bounds().height - lh) * 0.5f))};
}

Rect TextBox::text_area() const {
    Point o = text_origin();
    return {o.x, o.y, std::max(1.f, bounds().right() - kTextPadding - o.x), std::max(1.f, bounds().bottom() - o.y)};
}

void TextBox::begin_composition() {
    if (is_read_only) return;
    composition_start_ = caret_;
    composition_text_.clear();
    invalidate_render();
}

void TextBox::update_composition(const std::string& t) {
    if (is_read_only) return;
    if (composition_start_ < 0) begin_composition();
    composition_text_ = t;
    invalidate_render();
}

void TextBox::commit_composition() {
    if (composition_start_ < 0) return;
    int start = composition_start_;
    int old = caret_;
    std::string t = std::move(composition_text_);
    composition_start_ = -1;
    composition_text_.clear();
    caret_ = start;
    sel_start_ = start;
    sel_length_ = 0;
    if (!t.empty()) insert_text(t);
    else caret_ = old;
    invalidate_render();
}

void TextBox::cancel_composition() {
    composition_start_ = -1;
    composition_text_.clear();
    invalidate_render();
}

void TextBox::snapshot() {
    undo_stack_.push_back(text_);
    redo_stack_.clear();
}

void TextBox::undo() {
    if (undo_stack_.empty()) return;
    redo_stack_.push_back(text_);
    std::string prev = std::move(undo_stack_.back());
    undo_stack_.pop_back();
    set_text(std::move(prev));
    caret_ = std::min(caret_, static_cast<int>(text_.size()));
    clear_selection();
}

void TextBox::redo() {
    if (redo_stack_.empty()) return;
    undo_stack_.push_back(text_);
    std::string next = std::move(redo_stack_.back());
    redo_stack_.pop_back();
    set_text(std::move(next));
    caret_ = std::min(caret_, static_cast<int>(text_.size()));
    clear_selection();
}

void TextBox::insert_text(const std::string& t) {
    if (is_read_only || t.empty()) return;
    snapshot();
    replace_selection_core(t);
}

void TextBox::replace_selection(const std::string& t) {
    if (is_read_only) return;
    snapshot();
    replace_selection_core(t);
}

void TextBox::replace_selection_core(const std::string& t) {
    int start = sel_length_ > 0 ? sel_start_ : caret_;
    int len = sel_length_;
    std::string next = text_;
    next.replace(static_cast<std::size_t>(start), static_cast<std::size_t>(len), t);
    set_text(std::move(next));
    caret_ = start + static_cast<int>(t.size());
    sel_start_ = caret_;
    sel_length_ = 0;
    reset_caret_blink();
    selection_changed.emit();
    invalidate_render();
}

void TextBox::select(int start, int length) {
    int n = static_cast<int>(text_.size());
    sel_start_ = std::clamp(start, 0, n);
    sel_length_ = std::clamp(length, 0, n - sel_start_);
    selection_changed.emit();
    invalidate_render();
}

void TextBox::clear_selection() {
    sel_start_ = caret_;
    sel_length_ = 0;
    selection_changed.emit();
}

void TextBox::copy() const {
    if (sel_length_ > 0) Clipboard::set_text(selected_text());
}

void TextBox::cut() {
    if (sel_length_ == 0 || is_read_only) return;
    Clipboard::set_text(selected_text());
    replace_selection("");
}

void TextBox::paste() {
    if (!is_read_only) insert_text(Clipboard::get_text());
}

void TextBox::backspace() {
    if (sel_length_ > 0) { replace_selection(""); return; }
    if (caret_ > 0) {
        int prev = prev_grapheme(caret_);
        select(prev, caret_ - prev);
        replace_selection("");
    }
}

void TextBox::delete_forward() {
    if (sel_length_ > 0) { replace_selection(""); return; }
    if (caret_ < static_cast<int>(text_.size())) {
        int next = next_grapheme(caret_);
        select(caret_, next - caret_);
        replace_selection("");
    }
}

int TextBox::prev_grapheme(int idx) const {
    auto b = TextLayoutEngine::grapheme_boundaries(text_);
    for (int i = static_cast<int>(b.size()) - 1; i >= 0; --i)
        if (b[static_cast<std::size_t>(i)] < idx) return b[static_cast<std::size_t>(i)];
    return 0;
}

int TextBox::next_grapheme(int idx) const {
    auto b = TextLayoutEngine::grapheme_boundaries(text_);
    for (int v : b) if (v > idx) return v;
    return static_cast<int>(text_.size());
}

int TextBox::word_boundary_left(int idx) const {
    idx = std::clamp(idx, 0, static_cast<int>(text_.size()));
    while (idx > 0 && std::isspace(static_cast<unsigned char>(text_[static_cast<std::size_t>(idx - 1)]))) idx = prev_grapheme(idx);
    while (idx > 0 && !std::isspace(static_cast<unsigned char>(text_[static_cast<std::size_t>(idx - 1)]))) idx = prev_grapheme(idx);
    return idx;
}

int TextBox::word_boundary_right(int idx) const {
    int n = static_cast<int>(text_.size());
    idx = std::clamp(idx, 0, n);
    while (idx < n && !std::isspace(static_cast<unsigned char>(text_[static_cast<std::size_t>(idx)]))) idx = next_grapheme(idx);
    while (idx < n && std::isspace(static_cast<unsigned char>(text_[static_cast<std::size_t>(idx)]))) idx = next_grapheme(idx);
    return idx;
}

int TextBox::hit_index(Point pos) const {
    Rect area = text_area();
    auto layout = TextLayoutEngine::layout(display_text(), text_style(accepts_return), {area.width, area.height});
    return std::clamp(layout.hit_test(pos.x - area.x, pos.y - area.y), 0, static_cast<int>(text_.size()));
}

std::pair<int, int> TextBox::word_at(int i) const {
    if (text_.empty()) return {0, 0};
    int n = static_cast<int>(text_.size());
    i = std::clamp(i, 0, n - 1);
    auto is_word = [](unsigned char c) { return std::isalnum(c) || c == '_' || c == '.'; };
    bool kind = is_word(static_cast<unsigned char>(text_[static_cast<std::size_t>(i)]));
    bool ws = std::isspace(static_cast<unsigned char>(text_[static_cast<std::size_t>(i)])) != 0;
    int a = i, b = i;
    while (a > 0 && is_word(static_cast<unsigned char>(text_[static_cast<std::size_t>(a - 1)])) == kind &&
           (std::isspace(static_cast<unsigned char>(text_[static_cast<std::size_t>(a - 1)])) != 0) == ws) --a;
    while (b < n && is_word(static_cast<unsigned char>(text_[static_cast<std::size_t>(b)])) == kind &&
           (std::isspace(static_cast<unsigned char>(text_[static_cast<std::size_t>(b)])) != 0) == ws) ++b;
    return {a, b};
}

void TextBox::move_caret_to(int i, bool extend) {
    i = std::clamp(i, 0, static_cast<int>(text_.size()));
    if (extend) {
        if (sel_length_ == 0) sel_start_ = caret_;
        int anchor = (caret_ == sel_start_) ? (sel_start_ + sel_length_) : sel_start_;
        caret_ = i;
        sel_start_ = std::min(anchor, caret_);
        sel_length_ = std::abs(caret_ - anchor);
    } else {
        caret_ = i;
        sel_start_ = caret_;
        sel_length_ = 0;
    }
    reset_caret_blink();
    selection_changed.emit();
    invalidate_render();
}

Size TextBox::measure_core(Size available) {
    float w = TextLayoutEngine::measure_width(display_text(), text_style());
    float mw = std::max(80.f, w + 2.f * kTextPadding);
    return {is_finite(available.width) ? std::min(mw, available.width) : mw,
            is_finite(available.height) ? std::min(26.f, available.height) : 26.f};
}

void TextBox::render_text_contents(DrawingContext& dc, Color text_color) {
    auto opts = text_style(accepts_return);
    Rect area = text_area();
    std::string shown_raw = display_text();
    auto layout = TextLayoutEngine::layout_cached(shown_raw, opts, {accepts_return ? area.width : 1e5f, area.height});

    float scroll_x = 0.f;
    auto cg = layout.get_caret(caret_);
    if (!accepts_return && cg.x > area.width - 2.f) {
        scroll_x = cg.x - (area.width - 2.f);
    }

    dc.push_clip({area.x - 1.f, bounds().y + 1.f, area.width + 2.f, std::max(1.f, bounds().height - 2.f)});

    for (const Rect& sr : layout.get_selection_rects({sel_start_, sel_length_})) {
        dc.fill_rect({area.x + sr.x - scroll_x, area.y + sr.y, sr.width, std::max(1.f, sr.height)}, 0xFFCCE4FFu);
    }

    const std::string& shown = shown_raw.empty() ? placeholder_text : shown_raw;
    if (!shown.empty()) {
        Color col = shown_raw.empty() ? 0xFF8A9099u : (enabled() ? text_color : 0xFF9AA0A6u);
        dc.text({area.x - scroll_x, area.y, std::max(area.width + scroll_x, 1e4f), area.height}, shown, col, opts.font_size, 400.f, opts.font_family);
    }

    if (is_focused() && caret_visible_) {
        const float cx = std::round(area.x + cg.x - scroll_x);
        dc.fill_rect({cx, area.y + cg.y, 1.5f, std::max(12.f, cg.height)}, 0xFF111111u);
    }
    if (is_focused() && is_composing() && !composition_text_.empty()) {
        auto co = layout.get_caret(composition_start());
        float cw = std::max(8.f, TextLayoutEngine::measure_width(composition_text_, opts));
        Rect cr{area.x + co.x - scroll_x, area.y + co.y, cw, std::max(1.f, co.height)};
        dc.text(cr, composition_text_, 0xFF005FB8u, opts.font_size, 400.f, opts.font_family);
        dc.stroke_rect({cr.x, cr.bottom() - 2.f, cr.width, 2.f}, 0xFF005FB8u, 1.f);
    }

    dc.pop_clip();
}

void TextBox::render(DrawingContext& dc) {
    dc.fill_rect(bounds(), 0xFFFFFFFFu, 1.f, kBoxCornerRadius);
    dc.stroke_rect(bounds(), is_focused() ? 0xFF5B9BE6u : UiMetrics::kBoxBorder, 1.f, kBoxCornerRadius);
    render_text_contents(dc, 0xFF1F2328u);
}

// ----------------------------------------------------------------------------- NumberBox

NumberBox::NumberBox() {
    text_changed.connect([this] { validate_and_sync(); });
    key_down.connect([this](KeyEventArgs& e) {
        if (e.key == Keys::Up) { set_value(value_ + small_change); e.handled = true; }
        else if (e.key == Keys::Down) { set_value(value_ - small_change); e.handled = true; }
        else if (e.key == Keys::Enter) { e.handled = !commit(); }
    });
}

void NumberBox::set_value(double v) {
    double c = std::clamp(v, minimum, maximum);
    if (!allow_negative && c < 0.0) c = 0.0;
    value_ = c;
    valid_ = true;
    char fmt[16], buf[64];
    std::snprintf(fmt, sizeof fmt, "%%.%df", std::max(0, decimal_places));
    std::snprintf(buf, sizeof buf, fmt, value_);
    set_text(buf);
    value_changed.emit();
}

void NumberBox::validate_and_sync() {
    const std::string& t = text();
    bool all_ws = std::all_of(t.begin(), t.end(), [](unsigned char c) { return std::isspace(c) != 0; });
    if (all_ws) { valid_ = true; return; }
    char* end = nullptr;
    double v = std::strtod(t.c_str(), &end);
    while (end && *end && std::isspace(static_cast<unsigned char>(*end))) ++end;
    if (end && *end == '\0' && std::isfinite(v) && (allow_negative || v >= 0.0) && v >= minimum && v <= maximum) {
        valid_ = true;
        value_ = v;
    } else {
        valid_ = false;
    }
}

bool NumberBox::commit() {
    validate_and_sync();
    if (!valid_) return false;
    set_value(value_);
    return true;
}

void NumberBox::render(DrawingContext& dc) {
    dc.fill_rect(bounds(), 0xFFFFFFFFu, 1.f, kBoxCornerRadius);
    dc.stroke_rect(bounds(), valid_ ? (is_focused() ? 0xFF5B9BE6u : UiMetrics::kBoxBorder) : 0xFFB00020u, 1.f, kBoxCornerRadius);
    render_text_contents(dc, valid_ ? 0xFF111111u : 0xFFB00020u);
}

// ----------------------------------------------------------------------------- PasswordBox & RichEditBox

std::string PasswordBox::masked_text() const {
    auto b = TextLayoutEngine::grapheme_boundaries(text());
    std::size_t count = b.size() > 1 ? b.size() - 1 : 0;
    std::string out;
    out.reserve(count * 3);
    for (std::size_t i = 0; i < count; ++i) out += "\xE2\x80\xA2";
    return out;
}

void RichEditBox::set_formatting(std::string family, float size, FontWeight weight, FontStyle style) {
    set_font_family(std::move(family));
    set_font_size(size);
    set_font_weight(weight);
    set_font_style(style);
    formatting_changed.emit();
    invalidate_render();
}

} // namespace iui
