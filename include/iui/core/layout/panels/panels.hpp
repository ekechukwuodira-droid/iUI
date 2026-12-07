// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <any>
#include <memory>
#include <utility>
#include <vector>
#include "iui/core/base/event.hpp"
#include "iui/core/base/geometry.hpp"
#include "iui/core/property/property.hpp"
#include "iui/core/visual/visual.hpp"

namespace iui {

/// Factory for creating and recycling item visuals (used by ItemsControl / ItemsRepeater).
class IElementFactory {
public:
    virtual ~IElementFactory() = default;
    virtual std::unique_ptr<Visual> get_element(const std::any& data, int index, std::unique_ptr<Visual> recycled) = 0;
    virtual void recycle_element(std::unique_ptr<Visual> element, int index) = 0;
};

/// Base layout panel with optional background, spacing and orientation.
class LayoutPanel : public Visual {
public:
    Color background = 0;
    float spacing = 0.f;
    Orientation orientation = Orientation::Vertical;

    void render(DrawingContext& dc) override {
        if (background >> 24) dc.fill_rect(bounds(), background);
    }
};

/// Pixel, Auto (value == 0 && !is_star), or Star grid track length.
struct GridLength {
    float value = 0.f;
    bool is_star = false;

    static GridLength auto_size() { return {0.f, false}; }
    static GridLength pixel(float v) { return {std::max(0.f, v), false}; }
    static GridLength star(float v = 1.f) { return {std::max(0.f, v), true}; }
};

/// Two-dimensional grid panel with Pixel, Auto and Star rows/columns and attached Row/Column/Span properties.
class Grid : public Visual {
public:
    std::vector<GridLength> column_definitions;
    std::vector<GridLength> row_definitions;

    static const TypedProperty<int>& column_property();
    static const TypedProperty<int>& row_property();
    static const TypedProperty<int>& column_span_property();
    static const TypedProperty<int>& row_span_property();

    static void set_column(Visual& v, int c);
    static int get_column(const Visual& v);
    static void set_row(Visual& v, int r);
    static int get_row(const Visual& v);
    static void set_column_span(Visual& v, int s);
    static int get_column_span(const Visual& v);
    static void set_row_span(Visual& v, int s);
    static int get_row_span(const Visual& v);

protected:
    Size measure_core(Size available) override;
    void arrange_core(const Rect& r) override;

private:
    std::vector<float> resolve(const std::vector<GridLength>& defs, float total, bool columns) const;
};

/// Absolute-position panel using Canvas::Left and Canvas::Top attached properties.
class Canvas : public Visual {
public:
    static const TypedProperty<float>& left_property();
    static const TypedProperty<float>& top_property();

    static void set_left(Visual& v, float x);
    static float get_left(const Visual& v);
    static void set_top(Visual& v, float y);
    static float get_top(const Visual& v);

protected:
    Size measure_core(Size available) override;
    void arrange_core(const Rect& r) override;
};

enum class Dock { Left, Top, Right, Bottom };

/// Edge-docking panel using DockPanel::Dock attached property.
class DockPanel : public Visual {
public:
    static const TypedProperty<Dock>& dock_property();
    static void set_dock(Visual& v, Dock d);
    static Dock get_dock(const Visual& v);

    bool last_child_fill = true;

protected:
    Size measure_core(Size available) override;
    void arrange_core(const Rect& r) override;
};

/// Flow-wrapping layout panel.
class WrapPanel : public LayoutPanel {
public:
    explicit WrapPanel(Orientation o = Orientation::Horizontal, float sp = 0.f) {
        orientation = o;
        spacing = sp;
    }

protected:
    Size measure_core(Size available) override;
    void arrange_core(const Rect& r) override;
};

/// Virtualization-aware stack panel computing the visible + cache realization range.
class VirtualizingStackPanel : public LayoutPanel {
public:
    int first_realized_index() const { return first_realized_; }
    int last_realized_index() const { return last_realized_; }
    double cache_length = 2.0;
    double estimated_item_size = 28.0;
    double scroll_offset = 0.0;

    Event<> realization_range_changed;

    std::pair<int, int> compute_realization_range(int item_count, double viewport);

protected:
    Size measure_core(Size available) override;
    void arrange_core(const Rect& r) override;

private:
    int first_realized_ = 0;
    int last_realized_ = -1;
};

} // namespace iui
