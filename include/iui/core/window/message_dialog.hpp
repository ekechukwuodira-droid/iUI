// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "iui/core/base/geometry.hpp"

namespace iui {

class Button;
class DrawingContext;
class Visual;
class Window;

/// The look shared by the suite's dialogs (Windows 11 style): a white body with generous padding, a heading over
/// the text, and a light footer band whose buttons sit on the right, the default one in the accent colour.
struct DialogStyle {
    static constexpr Color kBackground = 0xFFFFFFFFu;
    static constexpr Color kFooter = 0xFFF3F4F6u;
    static constexpr Color kFooterBorder = 0xFFE3E6EAu;
    static constexpr Color kHeading = 0xFF1B1F24u;
    static constexpr Color kBody = 0xFF454B53u;
    static constexpr Color kLabel = 0xFF30353Bu;
    static constexpr float kPadding = 24.f;
    static constexpr float kFooterHeight = 64.f;
    static constexpr float kButtonHeight = 32.f;
    static constexpr float kButtonMinWidth = 96.f;
    static constexpr float kButtonGap = 8.f;
    static constexpr float kHeadingSize = 18.f;
    static constexpr float kBodySize = 13.f;
    static constexpr float kCorner = 4.f;

    /// Body background and (when `footer`) the footer band.
    static void paint(DrawingContext& dc, const Rect& bounds, bool footer = true);
    static Rect footer_rect(const Rect& bounds) { return {bounds.x, bounds.bottom() - kFooterHeight, bounds.width, kFooterHeight}; }
    /// The footer buttons, left to right, aligned on the right of the footer band.
    static void arrange_footer(const Rect& bounds, const std::vector<Button*>& buttons);
    /// Width a footer button needs for its text.
    static float button_width(const std::string& text);
};

enum class MessageIconKind { None, Information, Question, Warning, Error };

struct MessageDialogOptions {
    std::string caption;        // the window title (the app's name)
    std::string heading;        // the question or the problem, in a few words
    std::string body;           // the detail (may be empty; '\n' breaks lines)
    MessageIconKind icon = MessageIconKind::None;
    std::vector<std::string> buttons{"OK"};
    int default_button = 0;     // accent; Enter
    int cancel_button = -1;     // Escape and the close box (-1: the last button)
    float width = 440.f;
};

/// A modern message box drawn with iUI (replaces the system MessageBox): icon, heading, text and footer buttons.
class MessageDialog {
public:
    /// Shows the dialog over `owner` and waits. Returns the index of the button chosen (Escape / close: cancel_button).
    static int show(Window& owner, const MessageDialogOptions& options);
    /// The dialog's content and its height for the options (tests render it offscreen; `chose` gets the button index).
    static std::unique_ptr<Visual> create_content(const MessageDialogOptions& options, std::function<void(int)> chose);
    static float height_for(const MessageDialogOptions& options);
    /// Tests and scripted runs answer instead of a person (unset: show the dialog).
    static std::function<int(const MessageDialogOptions&)>& responder();
};

} // namespace iui
