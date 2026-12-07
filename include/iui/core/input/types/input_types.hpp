// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "iui/core/base/geometry.hpp"

namespace iui {

class Visual;

/// Framework key codes. The numbering follows the Win32 virtual-key table (a stable, well-known numbering);
/// other connectors map their native codes onto it.
enum class Keys : int {
    None = 0,
    Cancel = 0x03,
    Back = 0x08, Backspace = 0x08,
    Tab = 0x09,
    Clear = 0x0C,
    Enter = 0x0D,
    Shift = 0x10, Control = 0x11, Alt = 0x12, Pause = 0x13, CapsLock = 0x14,
    Escape = 0x1B,
    Space = 0x20, PageUp = 0x21, PageDown = 0x22, End = 0x23, Home = 0x24,
    Left = 0x25, Up = 0x26, Right = 0x27, Down = 0x28,
    Select = 0x29, Print = 0x2A, Execute = 0x2B, PrintScreen = 0x2C, Insert = 0x2D, Delete = 0x2E, Help = 0x2F,
    D0 = 0x30, D1, D2, D3, D4, D5, D6, D7, D8, D9,
    A = 0x41, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
    LeftWindows = 0x5B, RightWindows = 0x5C, Apps = 0x5D, Sleep = 0x5F,
    NumPad0 = 0x60, NumPad1, NumPad2, NumPad3, NumPad4, NumPad5, NumPad6, NumPad7, NumPad8, NumPad9,
    Multiply = 0x6A, Add = 0x6B, Separator = 0x6C, Subtract = 0x6D, Decimal = 0x6E, Divide = 0x6F,
    F1 = 0x70, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
    F13, F14, F15, F16, F17, F18, F19, F20, F21, F22, F23, F24,
    NumLock = 0x90, ScrollLock = 0x91,
    LeftShift = 0xA0, RightShift = 0xA1, LeftControl = 0xA2, RightControl = 0xA3, LeftAlt = 0xA4, RightAlt = 0xA5,
    OemSemicolon = 0xBA, OemPlus = 0xBB, OemComma = 0xBC, OemMinus = 0xBD, OemPeriod = 0xBE, OemQuestion = 0xBF,
    OemTilde = 0xC0, OemOpenBrackets = 0xDB, OemPipe = 0xDC, OemCloseBrackets = 0xDD, OemQuotes = 0xDE,
    Oem8 = 0xDF, OemBackslash = 0xE2
};

/// Modifier keys held during an input event (bitmask).
enum class ModifierKeys : unsigned {
    None = 0,
    Alt = 1,
    Control = 2,
    Shift = 4,
    Windows = 8
};
constexpr ModifierKeys operator|(ModifierKeys a, ModifierKeys b) {
    return static_cast<ModifierKeys>(static_cast<unsigned>(a) | static_cast<unsigned>(b));
}
constexpr ModifierKeys& operator|=(ModifierKeys& a, ModifierKeys b) { return a = a | b; }
constexpr ModifierKeys operator&(ModifierKeys a, ModifierKeys b) {
    return static_cast<ModifierKeys>(static_cast<unsigned>(a) & static_cast<unsigned>(b));
}
constexpr bool has_flag(ModifierKeys v, ModifierKeys f) { return (static_cast<unsigned>(v) & static_cast<unsigned>(f)) != 0; }

enum class PointerButton { None, Left, Right, Middle, X1, X2 };
enum class PointerKind { Mouse, Pen, Touch };

/// Buttons currently held (flags).
enum class PointerButtons : unsigned { None = 0, Left = 1, Right = 2, Middle = 4, X1 = 8, X2 = 16 };
constexpr PointerButtons operator|(PointerButtons a, PointerButtons b) { return static_cast<PointerButtons>(static_cast<unsigned>(a) | static_cast<unsigned>(b)); }
constexpr PointerButtons& operator|=(PointerButtons& a, PointerButtons b) { return a = a | b; }
constexpr bool has_flag(PointerButtons v, PointerButtons f) { return (static_cast<unsigned>(v) & static_cast<unsigned>(f)) != 0; }

enum class RoutingStrategy { Direct, Bubble, Tunnel };

/// The standard system cursors (values follow the Win32 OCR_* ids).
enum class StandardCursor : int {
    Arrow = 32512, IBeam = 32513, Wait = 32514, Cross = 32515, UpArrow = 32516,
    SizeNWSE = 32642, SizeNESW = 32643, SizeWE = 32644, SizeNS = 32645, SizeAll = 32646,
    No = 32648, Hand = 32649, AppStarting = 32650, Help = 32651,
};

struct RoutedEventArgs {
    Visual* source = nullptr;
    Visual* original_source = nullptr;
    bool handled = false;
    RoutingStrategy routing_strategy = RoutingStrategy::Direct;
};

struct KeyEventArgs;

/// A key plus modifiers, e.g. Ctrl+Shift+Z. Parses and prints the CorelDRAW-style form.
struct KeyGesture {
    Keys key = Keys::None;
    ModifierKeys modifiers = ModifierKeys::None;

    constexpr KeyGesture() = default;
    constexpr KeyGesture(Keys k, ModifierKeys m = ModifierKeys::None) : key(k), modifiers(m) {}

    bool operator==(const KeyGesture& o) const = default;
    bool operator<(const KeyGesture& o) const {
        if (key != o.key) return static_cast<int>(key) < static_cast<int>(o.key);
        return static_cast<unsigned>(modifiers) < static_cast<unsigned>(o.modifiers);
    }

    bool matches(const KeyEventArgs& e) const;
    std::string to_string() const;
    static std::string key_name(Keys key);
    static bool try_parse(std::string_view text, KeyGesture& out);
    static std::optional<KeyGesture> parse(std::string_view text);
};

/// One sampled pointer position, used for coalesced pen history.
struct PointerPoint {
    Point position{};
    float pressure = 0.f;
    float tilt_x = 0.f;
    float tilt_y = 0.f;
    float twist = 0.f;
    std::int64_t timestamp = 0;
};

struct PointerEventArgs {
    Point position{};                    // window DIPs
    PointerButton button = PointerButton::None;
    PointerKind kind = PointerKind::Mouse;
    PointerButtons buttons = PointerButtons::None;   // all buttons held now
    bool ctrl = false, shift = false, alt = false;
    int click_count = 1;
    int wheel_delta = 0;                 // 120 per notch, positive = up
    bool horizontal_wheel = false;
    std::int64_t timestamp_ms = 0;
    float pressure = 0.5f;
    bool eraser = false;                 // pen: inverted end / eraser
    bool handled = false;
    // Extended fields
    Point delta{};
    std::uint32_t pointer_id = 1;
    float tilt_x = 0.f, tilt_y = 0.f, twist = 0.f;
    bool is_barrel_button_pressed = false;
    bool is_in_contact = false;
    std::vector<PointerPoint> intermediate_points;
    Visual* source = nullptr;
    Visual* original_source = nullptr;
    RoutingStrategy routing_strategy = RoutingStrategy::Direct;

    bool is_primary() const { return button == PointerButton::Left; }
    ModifierKeys modifiers() const {
        return (alt ? ModifierKeys::Alt : ModifierKeys::None) |
               (ctrl ? ModifierKeys::Control : ModifierKeys::None) |
               (shift ? ModifierKeys::Shift : ModifierKeys::None);
    }
};

struct KeyEventArgs {
    Keys key = Keys::None;
    bool ctrl = false, shift = false, alt = false;
    bool system = false;                 // Alt combinations and F10
    bool repeat = false;
    bool handled = false;
    // Extended fields
    bool win = false;
    bool is_extended = false;
    int scan_code = 0;
    Visual* source = nullptr;
    Visual* original_source = nullptr;
    RoutingStrategy routing_strategy = RoutingStrategy::Direct;

    ModifierKeys modifiers() const {
        return (alt ? ModifierKeys::Alt : ModifierKeys::None) |
               (ctrl ? ModifierKeys::Control : ModifierKeys::None) |
               (shift ? ModifierKeys::Shift : ModifierKeys::None) |
               (win ? ModifierKeys::Windows : ModifierKeys::None);
    }
    KeyGesture gesture() const { return KeyGesture(key, modifiers()); }
};

inline bool KeyGesture::matches(const KeyEventArgs& e) const {
    return e.key == key && e.modifiers() == modifiers;
}

struct TextInputEventArgs {
    std::string text;                    // UTF-8
    bool is_composition = false;
    bool handled = false;
    Visual* source = nullptr;
    Visual* original_source = nullptr;
    RoutingStrategy routing_strategy = RoutingStrategy::Direct;
};

struct FocusEventArgs : RoutedEventArgs {};

struct PointerCaptureChangedEventArgs {
    Visual* old_capture = nullptr;
    Visual* new_capture = nullptr;
};

} // namespace iui
