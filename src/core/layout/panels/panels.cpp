// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/layout/panels/panels.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace iui {

// ----------------------------------------------------------------------------- Grid

const TypedProperty<int>& Grid::column_property() {
    static const auto p = TypedProperty<int>::register_attached("Grid.Column", "Grid", 0);
    return p;
}
const TypedProperty<int>& Grid::row_property() {
    static const auto p = TypedProperty<int>::register_attached("Grid.Row", "Grid", 0);
    return p;
}
const TypedProperty<int>& Grid::column_span_property() {
    static const auto p = TypedProperty<int>::register_attached("Grid.ColumnSpan", "Grid", 1);
    return p;
}
const TypedProperty<int>& Grid::row_span_property() {
    static const auto p = TypedProperty<int>::register_attached("Grid.RowSpan", "Grid", 1);
    return p;
}

void Grid::set_column(Visual& v, int c) { v.set_value(column_property(), std::max(0, c)); }
int Grid::get_column(const Visual& v) { return v.get_value(column_property()); }
void Grid::set_row(Visual& v, int r) { v.set_value(row_property(), std::max(0, r)); }
int Grid::get_row(const Visual& v) { return v.get_value(row_property()); }
void Grid::set_column_span(Visual& v, int s) { v.set_value(column_span_property(), std::max(1, s)); }
int Grid::get_column_span(const Visual& v) { return v.get_value(column_span_property()); }
void Grid::set_row_span(Visual& v, int s) { v.set_value(row_span_property(), std::max(1, s)); }
int Grid::get_row_span(const Visual& v) { return v.get_value(row_span_property()); }

std::vector<float> Grid::resolve(const std::vector<GridLength>& defs, float total, bool columns) const {
    int n = std::max(1, static_cast<int>(defs.size()));
    std::vector<float> result(static_cast<std::size_t>(n), 0.f);
    float stars = 0.f;
    for (int i = 0; i < n; ++i) {
        GridLength d = defs.empty() ? GridLength::star() : defs[static_cast<std::size_t>(i)];
        if (d.is_star) stars += d.value;
        else result[static_cast<std::size_t>(i)] = d.value;
    }
    if (!defs.empty()) {
        for (const auto& c : children()) {
            if (c->visibility() == Visibility::Collapsed) continue;
            int span = columns ? get_column_span(*c) : get_row_span(*c);
            int idx = columns ? get_column(*c) : get_row(*c);
            if (span == 1 && idx < n && defs[static_cast<std::size_t>(idx)].value == 0.f && !defs[static_cast<std::size_t>(idx)].is_star) {
                float desired = columns ? c->desired_size().width : c->desired_size().height;
                result[static_cast<std::size_t>(idx)] = std::max(result[static_cast<std::size_t>(idx)], desired);
            }
        }
    }
    float fixed_sum = std::accumulate(result.begin(), result.end(), 0.f);
    float finite_total = (is_nan(total) || !is_finite(total)) ? fixed_sum : total;
    float remaining = std::max(0.f, finite_total - fixed_sum);
    for (int i = 0; i < n; ++i) {
        GridLength d = defs.empty() ? GridLength::star() : defs[static_cast<std::size_t>(i)];
        if (d.is_star) result[static_cast<std::size_t>(i)] = (stars <= 0.f) ? 0.f : (remaining * d.value / stars);
    }
    return result;
}

Size Grid::measure_core(Size available) {
    for (auto& c : children()) c->measure(available);
    auto cols = column_definitions.empty() ? std::vector<GridLength>{GridLength::star()} : column_definitions;
    auto rows = row_definitions.empty() ? std::vector<GridLength>{GridLength::star()} : row_definitions;
    auto cw = resolve(cols, available.width, true);
    auto rh = resolve(rows, available.height, false);
    return {std::accumulate(cw.begin(), cw.end(), 0.f), std::accumulate(rh.begin(), rh.end(), 0.f)};
}

void Grid::arrange_core(const Rect& r) {
    auto cols = column_definitions.empty() ? std::vector<GridLength>{GridLength::star()} : column_definitions;
    auto rows = row_definitions.empty() ? std::vector<GridLength>{GridLength::star()} : row_definitions;
    auto cw = resolve(cols, r.width, true);
    auto rh = resolve(rows, r.height, false);
    for (auto& c : children()) {
        if (c->visibility() == Visibility::Collapsed) continue;
        int col = std::min(get_column(*c), static_cast<int>(cw.size()) - 1);
        int row = std::min(get_row(*c), static_cast<int>(rh.size()) - 1);
        int cs = std::min(get_column_span(*c), static_cast<int>(cw.size()) - col);
        int rs = std::min(get_row_span(*c), static_cast<int>(rh.size()) - row);
        float x = r.x + std::accumulate(cw.begin(), cw.begin() + col, 0.f);
        float y = r.y + std::accumulate(rh.begin(), rh.begin() + row, 0.f);
        float w = std::accumulate(cw.begin() + col, cw.begin() + col + cs, 0.f);
        float h = std::accumulate(rh.begin() + row, rh.begin() + row + rs, 0.f);
        c->arrange({x, y, w, h});
    }
}

// ----------------------------------------------------------------------------- Canvas

const TypedProperty<float>& Canvas::left_property() {
    static const auto p = TypedProperty<float>::register_attached("Canvas.Left", "Canvas", 0.f);
    return p;
}
const TypedProperty<float>& Canvas::top_property() {
    static const auto p = TypedProperty<float>::register_attached("Canvas.Top", "Canvas", 0.f);
    return p;
}
void Canvas::set_left(Visual& v, float x) { v.set_value(left_property(), x); }
float Canvas::get_left(const Visual& v) { return v.get_value(left_property()); }
void Canvas::set_top(Visual& v, float y) { v.set_value(top_property(), y); }
float Canvas::get_top(const Visual& v) { return v.get_value(top_property()); }

Size Canvas::measure_core(Size available) {
    for (auto& c : children()) c->measure(available);
    return {};
}

void Canvas::arrange_core(const Rect& r) {
    for (auto& c : children()) {
        if (c->visibility() == Visibility::Collapsed) continue;
        c->arrange({r.x + get_left(*c), r.y + get_top(*c), c->desired_size().width, c->desired_size().height});
    }
}

// ----------------------------------------------------------------------------- DockPanel

const TypedProperty<Dock>& DockPanel::dock_property() {
    static const auto p = TypedProperty<Dock>::register_attached("Dock", "DockPanel", Dock::Left);
    return p;
}
void DockPanel::set_dock(Visual& v, Dock d) { v.set_value(dock_property(), d); }
Dock DockPanel::get_dock(const Visual& v) { return v.get_value(dock_property()); }

Size DockPanel::measure_core(Size available) {
    float used_w = 0.f, used_h = 0.f, max_w = 0.f, max_h = 0.f;
    for (auto& c : children()) {
        if (c->visibility() == Visibility::Collapsed) continue;
        Size rem{is_finite(available.width) ? std::max(0.f, available.width - used_w) : available.width,
                 is_finite(available.height) ? std::max(0.f, available.height - used_h) : available.height};
        c->measure(rem);
        Size d = c->desired_size();
        Dock dk = get_dock(*c);
        if (dk == Dock::Left || dk == Dock::Right) {
            max_h = std::max(max_h, used_h + d.height);
            used_w += d.width;
        } else {
            max_w = std::max(max_w, used_w + d.width);
            used_h += d.height;
        }
    }
    return {std::max(max_w, used_w), std::max(max_h, used_h)};
}

void DockPanel::arrange_core(const Rect& r) {
    float l = r.x, t = r.y, rr = r.right(), b = r.bottom();
    std::vector<Visual*> vis;
    for (auto& c : children()) if (c->visibility() != Visibility::Collapsed) vis.push_back(c.get());
    for (std::size_t i = 0; i < vis.size(); ++i) {
        Visual* c = vis[i];
        if (i + 1 == vis.size() && last_child_fill) {
            c->arrange({l, t, std::max(0.f, rr - l), std::max(0.f, b - t)});
            continue;
        }
        Size d = c->desired_size();
        switch (get_dock(*c)) {
            case Dock::Left:
                c->arrange({l, t, std::min(d.width, std::max(0.f, rr - l)), std::max(0.f, b - t)});
                l += d.width; break;
            case Dock::Right:
                rr -= d.width;
                c->arrange({rr, t, d.width, std::max(0.f, b - t)}); break;
            case Dock::Top:
                c->arrange({l, t, std::max(0.f, rr - l), std::min(d.height, std::max(0.f, b - t))});
                t += d.height; break;
            case Dock::Bottom:
                b -= d.height;
                c->arrange({l, b, std::max(0.f, rr - l), d.height}); break;
        }
    }
}

// ----------------------------------------------------------------------------- WrapPanel

Size WrapPanel::measure_core(Size available) {
    bool horiz = orientation == Orientation::Horizontal;
    float limit = horiz ? available.width : available.height;
    if (is_nan(limit) || limit <= 0.f) limit = std::numeric_limits<float>::infinity();
    float line_main = 0.f, line_cross = 0.f, max_main = 0.f, total_cross = 0.f;
    for (auto& c : children()) {
        if (c->visibility() == Visibility::Collapsed) continue;
        c->measure(available);
        Size d = c->desired_size();
        float m = horiz ? d.width : d.height;
        float cr = horiz ? d.height : d.width;
        if (line_main > 0.f && line_main + spacing + m > limit) {
            max_main = std::max(max_main, line_main);
            total_cross += line_cross + spacing;
            line_main = m;
            line_cross = cr;
        } else {
            line_main += (line_main > 0.f ? spacing : 0.f) + m;
            line_cross = std::max(line_cross, cr);
        }
    }
    max_main = std::max(max_main, line_main);
    total_cross += line_cross;
    return horiz ? Size{max_main, total_cross} : Size{total_cross, max_main};
}

void WrapPanel::arrange_core(const Rect& r) {
    bool horiz = orientation == Orientation::Horizontal;
    float x = r.x, y = r.y, line = 0.f;
    for (auto& c : children()) {
        if (c->visibility() == Visibility::Collapsed) continue;
        Size d = c->desired_size();
        if (horiz && x + d.width > r.right() && x > r.x) { x = r.x; y += line + spacing; line = 0.f; }
        if (!horiz && y + d.height > r.bottom() && y > r.y) { y = r.y; x += line + spacing; line = 0.f; }
        c->arrange({x, y, d.width, d.height});
        if (horiz) { x += d.width + spacing; line = std::max(line, d.height); }
        else { y += d.height + spacing; line = std::max(line, d.width); }
    }
}

// ----------------------------------------------------------------------------- VirtualizingStackPanel

std::pair<int, int> VirtualizingStackPanel::compute_realization_range(int item_count, double viewport) {
    if (item_count <= 0 || viewport <= 0.0) return {0, -1};
    double sz = std::max(1.0, estimated_item_size);
    double cache = std::max(0.0, cache_length) * viewport;
    int first = std::max(0, static_cast<int>(std::floor((scroll_offset - cache) / sz)));
    int last = std::min(item_count - 1, static_cast<int>(std::ceil((scroll_offset + viewport + cache) / sz)));
    if (first != first_realized_ || last != last_realized_) {
        first_realized_ = first;
        last_realized_ = last;
        realization_range_changed.emit();
    }
    return {first, last};
}

Size VirtualizingStackPanel::measure_core(Size available) {
    float max_item = static_cast<float>(estimated_item_size);
    for (auto& c : children()) {
        c->measure({available.width, std::numeric_limits<float>::infinity()});
        max_item = std::max(max_item, orientation == Orientation::Vertical ? c->desired_size().height : c->desired_size().width);
    }
    float total = max_item * static_cast<float>(children().size());
    return orientation == Orientation::Vertical ? Size{is_finite(available.width) ? available.width : 0.f, total}
                                                : Size{total, is_finite(available.height) ? available.height : 0.f};
}

void VirtualizingStackPanel::arrange_core(const Rect& r) {
    float item = std::max(1.f, static_cast<float>(estimated_item_size));
    float off = static_cast<float>(scroll_offset);
    for (std::size_t i = 0; i < children().size(); ++i) {
        auto& c = children()[i];
        if (orientation == Orientation::Vertical) {
            c->arrange({r.x, r.y + static_cast<float>(i) * item - off, r.width, std::max(item, c->desired_size().height)});
        } else {
            c->arrange({r.x + static_cast<float>(i) * item - off, r.y, std::max(item, c->desired_size().width), r.height});
        }
    }
}

} // namespace iui
