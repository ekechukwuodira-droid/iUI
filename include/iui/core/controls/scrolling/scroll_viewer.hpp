// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include "iui/core/base/event.hpp"
#include "iui/core/controls/basic/basic.hpp"

namespace iui {

/// Scrollable clipped viewport around a single content Visual.
class ScrollViewer : public ContentControl {
public:
    ScrollViewer();

    bool vertical_scroll_bar_visibility = true;
    bool horizontal_scroll_bar_visibility = false;

    const Point& offset() const { return offset_; }
    const Size& viewport() const { return viewport_; }
    Size extent() const { return content() ? content()->desired_size() : Size{}; }
    bool can_scroll_vertically() const { return extent().height > viewport_.height; }
    bool can_scroll_horizontally() const { return extent().width > viewport_.width; }

    Event<> scroll_changed;

    void scroll_to(float x, float y);
    void line_down() { scroll_to(offset_.x, offset_.y + 32.f); }
    void line_up() { scroll_to(offset_.x, offset_.y - 32.f); }
    void page_down() { scroll_to(offset_.x, offset_.y + viewport_.height * 0.9f); }
    void page_up() { scroll_to(offset_.x, offset_.y - viewport_.height * 0.9f); }
    void mouse_wheel(float notches) { scroll_to(offset_.x, offset_.y - notches * 48.f); }

protected:
    Size measure_core(Size available) override;
    void arrange_core(const Rect& r) override;

private:
    Point offset_{};
    Size viewport_{};
};

} // namespace iui
