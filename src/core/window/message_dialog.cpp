// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/window/message_dialog.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include "iui/core/controls/basic/basic.hpp"
#include "iui/core/layout/text_layout/text_layout.hpp"
#include "iui/core/rendering/drawing/drawing.hpp"
#include "iui/core/window/window.hpp"

namespace iui {

namespace {

constexpr float kIcon = 32.f, kIconGap = 16.f, kHeadingGap = 8.f;

TextLayoutOptions text_options(float size, bool bold) {
    TextLayoutOptions o;
    o.font_family = "Segoe UI";
    o.font_size = size;
    o.font_weight = bold ? FontWeight::SemiBold : FontWeight::Normal;
    o.wrap = true;
    return o;
}

/// One wrapped block of text: its lines (byte ranges and offsets) for drawing, and its height.
struct Block {
    std::string text;
    TextLayoutResult layout;
    float height = 0;
};

Block wrap(const std::string& text, float size, bool bold, float width) {
    Block b;
    b.text = text;
    if (text.empty()) return b;
    b.layout = TextLayoutEngine::layout(text, text_options(size, bold), {std::max(40.f, width), std::numeric_limits<float>::infinity()});
    for (const auto& l : b.layout.lines()) b.height = std::max(b.height, l.y + l.height);
    return b;
}

void draw_block(DrawingContext& dc, const Block& b, float x, float y, float width, Color c, float size, bool bold) {
    for (const auto& l : b.layout.lines()) {
        std::string line = b.text.substr(static_cast<std::size_t>(l.start), static_cast<std::size_t>(l.length));
        while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.pop_back();
        dc.text({x, y + l.y, width, l.height}, line, c, size, bold ? 600.f : 400.f);
    }
}

class MessageContent final : public Visual {
public:
    MessageContent(MessageDialogOptions o, std::function<void(int)> chose) : o_(std::move(o)), chose_(std::move(chose)) {
        for (std::size_t i = 0; i < o_.buttons.size(); ++i) {
            auto* b = add_child(std::make_unique<Button>(o_.buttons[i]));
            b->set_accent(static_cast<int>(i) == o_.default_button);
            const int index = static_cast<int>(i);
            b->clicked.connect([this, index] { if (chose_) chose_(index); });
            buttons_.push_back(b);
        }
    }

    float text_width() const { return o_.width - 2 * DialogStyle::kPadding - (o_.icon != MessageIconKind::None ? kIcon + kIconGap : 0.f); }

    float height() const {
        const float w = text_width();
        float text_h = wrap(o_.heading, DialogStyle::kHeadingSize, true, w).height;
        if (!o_.body.empty()) text_h += (o_.heading.empty() ? 0.f : kHeadingGap) + wrap(o_.body, DialogStyle::kBodySize, false, w).height;
        const float top = std::max(text_h, o_.icon != MessageIconKind::None ? kIcon : 0.f);
        return DialogStyle::kPadding + top + DialogStyle::kPadding + 4.f + DialogStyle::kFooterHeight;
    }

    void render(DrawingContext& dc) override {
        const auto b = bounds();
        DialogStyle::paint(dc, b);
        float x = b.x + DialogStyle::kPadding;
        const float y = b.y + DialogStyle::kPadding;
        if (o_.icon != MessageIconKind::None) {
            Color c = 0xFF0067C0u;
            const char* glyph = "i";
            switch (o_.icon) {
                case MessageIconKind::Question: glyph = "?"; break;
                case MessageIconKind::Warning: c = 0xFFD97706u; glyph = "!"; break;
                case MessageIconKind::Error: c = 0xFFC42B1Cu; glyph = "\xC3\x97"; break;   // ×
                default: break;
            }
            const Rect r{x, y, kIcon, kIcon};
            dc.fill_ellipse(r, c);
            dc.text_in_box(r, glyph, 0xFFFFFFFFu, 18.f, 0.f, true, 700.f);
            x += kIcon + kIconGap;
        }
        const float w = text_width();
        float ty = y;
        if (!o_.heading.empty()) {
            const auto h = wrap(o_.heading, DialogStyle::kHeadingSize, true, w);
            draw_block(dc, h, x, ty, w, DialogStyle::kHeading, DialogStyle::kHeadingSize, true);
            ty += h.height + kHeadingGap;
        }
        if (!o_.body.empty()) draw_block(dc, wrap(o_.body, DialogStyle::kBodySize, false, w), x, ty, w, DialogStyle::kBody, DialogStyle::kBodySize, false);
    }

protected:
    Size measure_core(Size a) override {
        for (auto* b : buttons_) b->measure({DialogStyle::button_width(b->text()), DialogStyle::kButtonHeight});
        return {std::isfinite(a.width) ? a.width : o_.width, std::isfinite(a.height) ? a.height : height()};
    }
    void arrange_core(const Rect& r) override { DialogStyle::arrange_footer(r, buttons_); }

private:
    MessageDialogOptions o_;
    std::function<void(int)> chose_;
    std::vector<Button*> buttons_;
};

} // namespace

void DialogStyle::paint(DrawingContext& dc, const Rect& b, bool footer) {
    dc.fill_rect(b, kBackground);
    if (!footer) return;
    const auto f = footer_rect(b);
    dc.fill_rect(f, kFooter);
    dc.fill_rect({f.x, f.y, f.width, 1.f}, kFooterBorder);
}

float DialogStyle::button_width(const std::string& text) {
    return std::max(kButtonMinWidth, TextLayoutEngine::measure_width(text, {"Segoe UI", 12.f}) + 32.f);
}

void DialogStyle::arrange_footer(const Rect& bounds, const std::vector<Button*>& buttons) {
    const auto f = footer_rect(bounds);
    float x = f.right() - kPadding;
    const float y = f.y + (f.height - kButtonHeight) / 2;
    for (auto it = buttons.rbegin(); it != buttons.rend(); ++it) {
        Button* b = *it;
        if (!b || !b->visible()) continue;
        const float w = button_width(b->text());
        x -= w;
        b->set_corner_radius(kCorner);
        b->arrange({x, y, w, kButtonHeight});
        x -= kButtonGap;
    }
}

std::function<int(const MessageDialogOptions&)>& MessageDialog::responder() {
    static std::function<int(const MessageDialogOptions&)> f;
    return f;
}

std::unique_ptr<Visual> MessageDialog::create_content(const MessageDialogOptions& options, std::function<void(int)> chose) {
    return std::make_unique<MessageContent>(options, std::move(chose));
}

float MessageDialog::height_for(const MessageDialogOptions& options) { return MessageContent(options, nullptr).height(); }

int MessageDialog::show(Window& owner, const MessageDialogOptions& o) {
    const int count = static_cast<int>(o.buttons.size());
    const int cancel = o.cancel_button >= 0 && o.cancel_button < count ? o.cancel_button : count - 1;
    if (auto& r = responder()) return r(o);
    WindowOptions wo;
    wo.kind = WindowKind::Dialog;
    wo.owner = &owner;
    wo.startup_location = WindowStartupLocation::CenterOwner;
    wo.show_in_taskbar = false;
    wo.resizable = false;
    wo.size_is_client = true;
    Window dlg(o.caption, static_cast<int>(o.width), static_cast<int>(std::ceil(height_for(o))), wo);
    int result = cancel;
    dlg.set_content(create_content(o, [&](int i) { result = i; dlg.set_dialog_result(i == cancel ? DialogResult::Cancel : DialogResult::Ok); }));
    dlg.preview_key_down.connect([&](KeyEventArgs& e) {
        if (e.key == Keys::Escape) { e.handled = true; result = cancel; dlg.set_dialog_result(DialogResult::Cancel); }
        else if (e.key == Keys::Enter && o.default_button >= 0 && o.default_button < count) {
            e.handled = true;
            result = o.default_button;
            dlg.set_dialog_result(DialogResult::Ok);
        }
    });
    dlg.show_dialog(owner);
    return result;
}

} // namespace iui
