// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "iui/core/visual/visual.hpp"

namespace iui {

class Cursor;

/// Which visual receives pointer events regardless of position.
class MouseCapture {
public:
    Visual* captured() const { return captured_; }
    void capture(Visual* v);
    void release();
    /// Raised with the new capture target (null when released).
    Event<Visual*> changed;
private:
    friend class InputManager;
    Visual* captured_ = nullptr;
};

class FocusManager {
public:
    Visual* focused() const { return focused_; }
    void set_focus(Visual* v);
    void clear() { set_focus(nullptr); }
private:
    friend class InputManager;
    Visual* focused_ = nullptr;
};

/// Routes pointer, key and text input to visuals: hit testing, capture, focus, hover enter/exit, click counting,
/// preview (tunnelling) then bubbling events. Platform-neutral: connectors feed it already-translated events.
class InputManager {
public:
    InputManager();
    ~InputManager();
    InputManager(const InputManager&) = delete;
    InputManager& operator=(const InputManager&) = delete;

    MouseCapture mouse_capture;
    FocusManager focus;
    int double_click_time_ms = 500;
    float double_click_distance = 4;

    Point last_pointer_position() const { return last_position_; }
    /// The visual under the pointer (null when the pointer is outside the window).
    Visual* hovered() const { return hover_; }

    void process_pointer_moved(Visual& root, PointerEventArgs& e);
    void process_pointer_pressed(Visual& root, PointerEventArgs& e);
    void process_pointer_released(Visual& root, PointerEventArgs& e);
    void process_pointer_wheel(Visual& root, PointerEventArgs& e);
    void process_pointer_leave();
    bool process_key(Visual& root, KeyEventArgs& e);
    bool process_key_up(Visual& root, KeyEventArgs& e);
    void process_text(Visual& root, TextInputEventArgs& e);

    /// The cursor for the visual under the point (the nearest ancestor that sets one), else Arrow.
    StandardCursor resolve_cursor(Visual& root, Point p);
    std::shared_ptr<Cursor> resolve_custom_cursor(Visual& root, Point p);

    /// Forget a visual that is being destroyed (called automatically by ~Visual).
    static void visual_destroyed(Visual* v);

private:
    Visual* target_for(Visual& root, Point p);
    void update_hover(Visual* target);
    void forget(Visual* v);

    Visual* hover_ = nullptr;
    Point last_position_{};
    std::int64_t last_click_time_ = -1'000'000;
    Point last_click_position_{};
    PointerButton last_click_button_ = PointerButton::None;
    int click_count_ = 0;
};

/// Joins UTF-16 surrogate pairs that platforms deliver as two character events, producing UTF-8 text.
class TextInputAssembler {
public:
    /// Feeds one UTF-16 code unit. Returns completed UTF-8 text, or nothing while waiting for a pair.
    std::optional<std::string> feed(char16_t c);
    static bool is_text_character(char32_t c) { return !(c < 0x20 || (c >= 0x7F && c < 0xA0)); }
    void reset() { pending_high_ = 0; }
    static std::string to_utf8(char32_t cp);
private:
    char16_t pending_high_ = 0;
};

} // namespace iui
