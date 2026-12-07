// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <any>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "iui/core/base/event.hpp"
#include "iui/core/base/geometry.hpp"
#include "iui/core/commands/core/commands.hpp"
#include "iui/core/layout/text_layout/text_layout.hpp"
#include "iui/core/rendering/drawing/drawing.hpp"
#include "iui/core/styling/templates/templates.hpp"
#include "iui/core/visual/visual.hpp"

namespace iui {

/// A control that hosts a single child visual as its content.
class ContentControl : public Control {
public:
    Visual* content() const { return content_; }
    template <class T>
    T* set_content(std::unique_ptr<T> child) {
        T* raw = child.get();
        set_content_impl(std::move(child));
        return raw;
    }
    std::unique_ptr<Visual> take_content();

    HorizontalAlignment horizontal_content_alignment = HorizontalAlignment::Stretch;
    VerticalAlignment vertical_content_alignment = VerticalAlignment::Stretch;

protected:
    Size measure_core(Size available) override;
    void arrange_core(const Rect& r) override;

private:
    void set_content_impl(std::unique_ptr<Visual> child);
    Visual* content_ = nullptr;
};

/// Draws a background, rounded border and padding around a single child visual.
class Border : public ContentControl {
public:
    Visual* child() const { return content(); }
    template <class T>
    T* set_child(std::unique_ptr<T> c) { return set_content(std::move(c)); }

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;
    void arrange_core(const Rect& r) override;
};

/// Push button supporting click, keyboard activation (Enter/Space), ICommand, and access keys.
class Button : public ContentControl {
public:
    explicit Button(std::string text = {});

    const std::string& text() const { return text_; }
    void set_text(std::string t);

    std::shared_ptr<ICommand> command;
    std::any command_parameter;
    bool is_pressed() const { return pressed_; }
    /// Drawn in the accent colour: the default button of a dialog.
    bool is_accent() const { return accent_; }
    void set_accent(bool v) { if (accent_ != v) { accent_ = v; invalidate_render(); } }

    Event<> clicked;
    Event<> text_changed;

    void perform_click();
    void press() { perform_click(); }
    void invoke_access_key() override { perform_click(); }

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;
    virtual bool is_checked_visual() const { return false; }

private:
    std::string text_;
    bool pressed_ = false;
    bool accent_ = false;
};

/// Button with a two-state checked/unchecked toggle.
class ToggleButton : public Button {
public:
    explicit ToggleButton(std::string text = {});

    bool is_checked() const { return checked_; }
    void set_checked(bool v);
    void toggle() { set_checked(!checked_); }

    Event<> checked;
    Event<> unchecked;
    Event<> checked_changed;

protected:
    bool is_checked_visual() const override { return checked_; }

private:
    bool checked_ = false;
};

/// Two- or three-state check box with crisp vector tick and label.
class CheckBox final : public ToggleButton {
public:
    explicit CheckBox(std::string label = {});

    const std::string& label() const { return text(); }
    void set_label(std::string s) { set_text(std::move(s)); }
    bool is_three_state = false;
    std::optional<bool> state() const { return state_; }
    void cycle_state();

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    std::optional<bool> state_ = false;
};

/// Mutually exclusive radio button grouped by group_name.
class RadioButton final : public ToggleButton {
public:
    explicit RadioButton(std::string label = {}, std::string group = {});
    ~RadioButton() override;

    std::string group_name;

    void render(DrawingContext& dc) override;
};

/// Collapsible section with a header and expandable content.
class Expander final : public ContentControl {
public:
    explicit Expander(std::string header = {});

    std::string header;
    bool is_expanded() const { return expanded_; }
    void set_expanded(bool v);
    void toggle() { set_expanded(!expanded_); }

    Event<> expanded_changed;

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;
    void arrange_core(const Rect& r) override;

private:
    bool expanded_ = true;
};

/// Simple text label control.
class Label final : public ContentControl {
public:
    explicit Label(std::string text = {});

    const std::string& text() const { return text_; }
    void set_text(std::string t) { if (text_ != t) { text_ = std::move(t); invalidate_measure(); } }

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    std::string text_;
};

/// Image visual drawing a path-backed image with configurable StretchMode.
class ImageVisual final : public Visual {
public:
    explicit ImageVisual(std::string source = {}, StretchMode stretch = StretchMode::Uniform)
        : source_(std::move(source)), stretch_(stretch) {}

    const std::string& source() const { return source_; }
    void set_source(std::string s) { if (source_ != s) { source_ = std::move(s); invalidate_render(); } }
    StretchMode stretch() const { return stretch_; }
    void set_stretch(StretchMode s) { if (stretch_ != s) { stretch_ = s; invalidate_render(); } }

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    std::string source_;
    StretchMode stretch_ = StretchMode::Uniform;
};

/// Thin horizontal or vertical hairline divider.
class Separator : public Control {
public:
    explicit Separator(Orientation o = Orientation::Horizontal) : orientation(o) { set_focusable(false); }
    Orientation orientation = Orientation::Horizontal;

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;
};

/// ContentControl carrying a text header.
class HeaderedContentControl : public ContentControl {
public:
    std::string header;
};

/// Fluent pill-style on/off switch.
class ToggleSwitch final : public ToggleButton {
public:
    explicit ToggleSwitch(std::string header_text = {});

    std::string on_content = "On";
    std::string off_content = "Off";
    std::string header;

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;
};

/// Star rating control (0..max_rating) with keyboard and pointer support.
class RatingControl final : public Control {
public:
    RatingControl();

    int max_rating = 5;
    bool is_read_only = false;
    int value() const { return value_; }
    void set_value(int v);

    Event<> value_changed;

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    int value_ = 0;
};

} // namespace iui
