// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <string>
#include <vector>
#include "iui/core/base/event.hpp"
#include "iui/core/controls/basic/basic.hpp"
#include "iui/core/controls/selection/selection.hpp"
#include "iui/core/styling/theme/theme.hpp"

namespace iui {

/// Collapsible navigation pane selector (left sidebar with open/compact widths).
class NavigationView : public Selector {
public:
    NavigationView();

    bool is_pane_open() const { return pane_open_; }
    void set_pane_open(bool open);
    float open_pane_length = 320.0f;
    float compact_pane_length = 48.0f;
    float item_height = 36.0f;

    Event<> pane_toggled;
    void toggle_pane() { set_pane_open(!pane_open_); }

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    bool pane_open_ = true;
    int hover_index_ = -1;
};

/// Horizontal clickable trail of path/hierarchy segments.
class BreadcrumbBar : public ItemsControl {
public:
    BreadcrumbBar();

    int last_invoked_index() const { return last_invoked_index_; }
    Event<int> item_invoked;
    void invoke_item(int index);

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    std::vector<Rect> segment_rects() const;
    int last_invoked_index_ = -1;
    int hover_index_ = -1;
};

/// Page-indicator dots (pips) with Next/Previous stepping and click/keyboard navigation.
class PipsPager : public Control {
public:
    PipsPager();

    int number_of_pages() const { return number_of_pages_; }
    void set_number_of_pages(int count);

    int selected_page_index() const { return selected_index_; }
    void set_selected_page_index(int index);

    Event<> page_changed;
    void next();
    void previous();

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    int number_of_pages_ = 1;
    int selected_index_ = 0;
};

} // namespace iui
