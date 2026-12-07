// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <limits>
#include <string>
#include <vector>
#include "iui/core/base/event.hpp"
#include "iui/core/commands/core/commands.hpp"
#include "iui/core/controls/basic/basic.hpp"
#include "iui/core/controls/scrolling/scroll_viewer.hpp"
#include "iui/core/layout/text_layout/text_layout.hpp"
#include "iui/core/services/clipboard.hpp"

namespace iui {

/// UTF-8 aware text editor with caret, selection, IME composition, undo/redo, and clipboard integration.
class TextBox : public Control, public ITextInputTarget {
public:
    static constexpr float kTextPadding = 6.f;
    static constexpr float kBoxCornerRadius = 3.f;

    TextBox();

    const std::string& text() const { return text_; }
    void set_text(std::string value);

    int caret_index() const { return caret_; }
    int selection_start() const { return sel_start_; }
    int selection_length() const { return sel_length_; }
    std::string selected_text() const;

    bool is_composing() const { return composition_start_ >= 0; }
    const std::string& composition_text() const { return composition_text_; }
    int composition_start() const { return std::max(0, composition_start_); }

    bool accepts_return = false;
    bool accepts_tab = false;
    bool is_read_only = false;
    bool select_all_on_focus = false;
    std::string placeholder_text;

    Event<> text_changed;
    Event<> selection_changed;
    Event<> input_capture_requested;

    static TextLayoutOptions text_style(bool multiline = false);
    Point text_origin() const;
    Rect text_area() const;

    void begin_composition();
    void update_composition(const std::string& text);
    void commit_composition();
    void cancel_composition();

    void insert_text(const std::string& text);
    void replace_selection(const std::string& text);
    void select(int start, int length);
    void select_all() { select(0, static_cast<int>(text_.size())); }
    void clear_selection();
    void copy() const;
    void cut();
    void paste();
    void backspace();
    void delete_forward();
    void undo();
    void redo();

    void render(DrawingContext& dc) override;
    bool wants_tick() const override { return is_focused() && !is_read_only; }
    void tick(double dt) override;

protected:
    Size measure_core(Size available) override;
    virtual std::string display_text() const { return text_; }
    void render_text_contents(DrawingContext& dc, Color text_color);

private:
    void reset_caret_blink();
    void snapshot();
    void replace_selection_core(const std::string& text);
    int hit_index(Point pos) const;
    std::pair<int, int> word_at(int byte_index) const;
    int prev_grapheme(int byte_index) const;
    int next_grapheme(int byte_index) const;
    int word_boundary_left(int byte_index) const;
    int word_boundary_right(int byte_index) const;
    void move_caret_to(int byte_index, bool extend);

    std::string text_;
    int caret_ = 0;
    int sel_start_ = 0;
    int sel_length_ = 0;
    int composition_start_ = -1;
    std::string composition_text_;
    std::vector<std::string> undo_stack_;
    std::vector<std::string> redo_stack_;
    bool focused_by_press_ = false;
    int drag_anchor_ = -1;
    double blink_time_ = 0.0;
    bool caret_visible_ = true;
};

/// Numeric text box with range validation, precision formatting, and Up/Down stepping.
class NumberBox final : public TextBox {
public:
    NumberBox();

    double minimum = -std::numeric_limits<double>::max();
    double maximum = std::numeric_limits<double>::max();
    double small_change = 1.0;
    int decimal_places = 2;
    bool allow_negative = true;

    bool is_valid() const { return valid_; }
    double value() const { return value_; }
    void set_value(double v);
    bool commit();

    Event<> value_changed;
    void render(DrawingContext& dc) override;

private:
    void validate_and_sync();
    double value_ = 0.0;
    bool valid_ = true;
};

/// TextBox that renders its characters masked as bullets while retaining the actual password text.
class PasswordBox final : public TextBox {
public:
    const std::string& password() const { return text(); }
    void set_password(std::string pw) { set_text(std::move(pw)); }
    std::string masked_text() const;

protected:
    std::string display_text() const override { return masked_text(); }
};

/// Rich-formatted multi-line text box.
class RichEditBox final : public TextBox {
public:
    RichEditBox() { accepts_return = true; }

    TextAlignment text_alignment = TextAlignment::Left;
    Event<> formatting_changed;

    void set_formatting(std::string family, float size, FontWeight weight, FontStyle style);
};

} // namespace iui
