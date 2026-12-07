// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/visual/visual.hpp"
#include <algorithm>
#include <limits>
#include <stdexcept>
#include "iui/core/input/routing/input.hpp"
#include "iui/core/layout/text_layout/text_layout.hpp"
#include "iui/core/text/text.hpp"
#include "iui/core/window/window.hpp"

namespace iui {

const TypedProperty<std::string>& Visual::font_family_property() {
    static const auto p = TypedProperty<std::string>::register_property("FontFamily", "Visual", std::string("Segoe UI"), true);
    return p;
}

const TypedProperty<float>& Visual::font_size_property() {
    static const auto p = TypedProperty<float>::register_property("FontSize", "Visual", 12.f, true);
    return p;
}

const TypedProperty<Color>& Visual::foreground_property() {
    static const auto p = TypedProperty<Color>::register_property("Foreground", "Visual", static_cast<Color>(0xFF1F2328u), true);
    return p;
}

Visual::Visual() = default;

Visual::~Visual() { InputManager::visual_destroyed(this); }

std::any Visual::get_value(const DependencyProperty* p) const {
    if (!p) return {};
    auto it = properties_.find(p);
    if (it != properties_.end()) return it->second;
    if (p->metadata().inherits && parent_) return parent_->get_value(p);
    return p->metadata().default_value;
}

void Visual::set_value(const DependencyProperty* p, std::any value) {
    if (!p) return;
    if (!p->accepts(value)) throw std::invalid_argument("Type mismatch for DependencyProperty '" + p->name() + "'.");
    if (p->metadata().validate && !p->metadata().validate(value))
        throw std::invalid_argument("Validation failed for DependencyProperty '" + p->name() + "'.");
    if (p->metadata().coerce) value = p->metadata().coerce(*this, value);
    std::any old = get_value(p);
    if (p->values_equal(old, value)) return;
    properties_[p] = value;
    DependencyPropertyChangedEventArgs e{p, old, value};
    if (p->metadata().changed) p->metadata().changed(*this, e);
    on_property_changed(e);
    dependency_property_changed.emit(e);
    propagate_inherited(p);
    invalidate_measure();
    invalidate_render();
}

bool Visual::has_local_value(const DependencyProperty* p) const {
    return p && properties_.count(p) > 0;
}

std::any Visual::read_local_value(const DependencyProperty* p) const {
    if (!p) return {};
    auto it = properties_.find(p);
    return it != properties_.end() ? it->second : std::any{};
}

void Visual::clear_value(const DependencyProperty* p) {
    if (!p) return;
    auto it = properties_.find(p);
    if (it == properties_.end()) return;
    std::any old = it->second;
    properties_.erase(it);
    std::any now = get_value(p);
    if (!p->values_equal(old, now)) {
        DependencyPropertyChangedEventArgs e{p, old, now};
        if (p->metadata().changed) p->metadata().changed(*this, e);
        on_property_changed(e);
        dependency_property_changed.emit(e);
        propagate_inherited(p);
        invalidate_measure();
        invalidate_render();
    }
}

void Visual::propagate_inherited(const DependencyProperty* p) {
    if (!p || !p->metadata().inherits) return;
    std::any inherited = get_value(p);
    for (auto& child : children_) {
        if (child->properties_.count(p) > 0) continue;
        DependencyPropertyChangedEventArgs e{p, std::any{}, inherited};
        if (p->metadata().changed) p->metadata().changed(*child, e);
        child->on_property_changed(e);
        child->dependency_property_changed.emit(e);
        child->invalidate_measure();
        child->invalidate_render();
        child->propagate_inherited(p);
    }
}

bool Visual::is_ancestor_of(const Visual* descendant) const {
    for (const Visual* v = descendant; v; v = v->parent_) {
        if (v == this) return true;
    }
    return false;
}

void Visual::attach(std::unique_ptr<Visual> child, std::size_t index) {
    if (!child) return;
    if (child.get() == this || child->is_ancestor_of(this)) {
        throw std::invalid_argument("Cannot attach a Visual to itself or one of its descendants.");
    }
    child->parent_ = this;
    index = std::min(index, children_.size());
    children_.insert(children_.begin() + static_cast<std::ptrdiff_t>(index), std::move(child));
    invalidate_measure();
}

std::unique_ptr<Visual> Visual::remove_child(Visual* child) {
    for (auto it = children_.begin(); it != children_.end(); ++it) {
        if (it->get() == child) {
            InputManager::visual_destroyed(child);
            auto out = std::move(*it);
            children_.erase(it);
            out->parent_ = nullptr;
            invalidate_measure();
            return out;
        }
    }
    return nullptr;
}

void Visual::clear_children() {
    while (!children_.empty()) remove_child(children_.back().get());
}

Visual* Visual::root() { Visual* v = this; while (v->parent_) v = v->parent_; return v; }
const Visual* Visual::root() const { const Visual* v = this; while (v->parent_) v = v->parent_; return v; }
Window* Visual::window() { return dynamic_cast<Window*>(root()); }

void Visual::set_cursor(std::optional<StandardCursor> c) {
    cursor_ = c;
    root()->on_descendant_cursor_changed(*this);
}

void Visual::set_custom_cursor(std::shared_ptr<Cursor> c) {
    if (custom_cursor_ == c) return;
    custom_cursor_ = std::move(c);
    root()->on_descendant_cursor_changed(*this);
}

void Visual::invalidate_measure() {
    for (Visual* v = this; v; v = v->parent_) { v->measure_valid_ = false; v->arrange_valid_ = false; }
    invalidate_render();
}
void Visual::invalidate_arrange() {
    for (Visual* v = this; v; v = v->parent_) v->arrange_valid_ = false;
    invalidate_render();
}
void Visual::invalidate_render() {
    Visual* r = root();
    r->on_descendant_render_invalidated(*this);
}

Size Visual::measure_core(Size available) {
    for (auto& c : children_) c->measure(available);
    return {is_nan(width_) ? 0.f : width_, is_nan(height_) ? 0.f : height_};
}

void Visual::arrange_core(const Rect& r) {
    for (auto& c : children_) c->arrange(r);
}

void Visual::measure(Size available) {
    if (visibility_ == Visibility::Collapsed) { desired_ = {}; measure_valid_ = true; return; }
    if (measure_valid_ && available == last_available_) return;
    last_available_ = available;
    Size a = available;
    if (!is_nan(a.width) && is_finite(a.width)) a.width = std::max(0.f, a.width - margin_.horizontal());
    if (!is_nan(a.height) && is_finite(a.height)) a.height = std::max(0.f, a.height - margin_.vertical());
    if (!is_nan(width_)) a.width = width_;
    if (!is_nan(height_)) a.height = height_;
    Size d = measure_core(a);
    if (!is_nan(width_)) d.width = width_;
    if (!is_nan(height_)) d.height = height_;
    d.width = std::clamp(d.width, min_width_, max_width_);
    d.height = std::clamp(d.height, min_height_, max_height_);
    d.width += margin_.horizontal();
    d.height += margin_.vertical();
    desired_ = d;
    measure_valid_ = true;
}

void Visual::arrange(const Rect& r) {
    if (visibility_ == Visibility::Collapsed) { bounds_ = {}; arrange_valid_ = true; return; }
    Rect final_r{
        r.x + margin_.left,
        r.y + margin_.top,
        std::max(0.f, r.width - margin_.horizontal()),
        std::max(0.f, r.height - margin_.vertical())
    };
    // Left / Center / Right (Top / Center / Bottom): the desired size, placed in the slot; Stretch fills it.
    if (h_align_ != HorizontalAlignment::Stretch) {
        const float w = std::min(final_r.width, std::max(0.f, desired_.width - margin_.horizontal()));
        if (h_align_ == HorizontalAlignment::Center) final_r.x += (final_r.width - w) / 2;
        else if (h_align_ == HorizontalAlignment::Right) final_r.x += final_r.width - w;
        final_r.width = w;
    }
    if (v_align_ != VerticalAlignment::Stretch) {
        const float h = std::min(final_r.height, std::max(0.f, desired_.height - margin_.vertical()));
        if (v_align_ == VerticalAlignment::Center) final_r.y += (final_r.height - h) / 2;
        else if (v_align_ == VerticalAlignment::Bottom) final_r.y += final_r.height - h;
        final_r.height = h;
    }
    if (arrange_valid_ && final_r == bounds_) return;
    bounds_ = final_r;
    arrange_core(final_r);
    arrange_valid_ = true;
}

Visual* Visual::hit_test(Point p) {
    if (!visible_ || !hit_test_visible_) return nullptr;
    if (!bounds_.contains(p)) {
        if (clip_) return nullptr;
        bool inside_child = false;
        for (auto& c : children_) if (c->visible() && c->bounds().contains(p)) { inside_child = true; break; }
        if (!inside_child) return nullptr;
    }
    std::vector<Visual*> order;
    order.reserve(children_.size());
    for (auto& c : children_) order.push_back(c.get());
    std::stable_sort(order.begin(), order.end(), [](Visual* a, Visual* b) { return a->z_index_ < b->z_index_; });
    for (auto it = order.rbegin(); it != order.rend(); ++it)
        if (Visual* hit = (*it)->hit_test(p)) return hit;
    return (hit_test_self_ && bounds_.contains(p)) ? this : nullptr;
}

// ----------------------------------------------------------------------------- StackPanel

Size StackPanel::measure_core(Size available) {
    const bool vertical = orientation_ == Orientation::Vertical;
    float main = 0, cross = 0;
    int count = 0;
    for (auto& c : children()) {
        if (c->visibility() == Visibility::Collapsed) continue;
        c->measure(vertical ? Size{available.width, kNaN} : Size{kNaN, available.height});
        const Size d = c->desired_size();
        main += (vertical ? d.height : d.width) + (count++ ? spacing_ : 0);
        cross = std::max(cross, vertical ? d.width : d.height);
    }
    return vertical ? Size{cross, main} : Size{main, cross};
}

void StackPanel::arrange_core(const Rect& r) {
    const bool vertical = orientation_ == Orientation::Vertical;
    float pos = vertical ? r.y : r.x;
    for (auto& c : children()) {
        if (c->visibility() == Visibility::Collapsed) continue;
        const Size d = c->desired_size();
        if (vertical) { c->arrange({r.x, pos, r.width, d.height}); pos += d.height + spacing_; }
        else { c->arrange({pos, r.y, d.width, r.height}); pos += d.width + spacing_; }
    }
}

// ----------------------------------------------------------------------------- RectangleVisual

Size RectangleVisual::measure_core(Size) { return {is_nan(width()) ? 0.f : width(), is_nan(height()) ? 0.f : height()}; }

void RectangleVisual::render(DrawingContext& dc) {
    if (fill >> 24) dc.fill_rect(bounds(), fill, opacity(), corner_radius);
    if (stroke >> 24) dc.stroke_rect(bounds(), stroke, stroke_thickness, corner_radius);
}

// ----------------------------------------------------------------------------- TextVisual

Size TextVisual::measure_core(Size available) {
    TextStyle st{font_family(), font_size(), static_cast<float>(font_weight), font_style != FontStyle::Normal};
    auto fm = TextMeasurement::metrics(st);
    float w = TextMeasurement::width(text_, st);
    float lh = fm.line_height > 0 ? fm.line_height : std::max(1.f, st.size) * 1.25f;
    if (wrap && !is_nan(available.width) && is_finite(available.width) && available.width > 0 && w > available.width) {
        const auto layout = TextLayoutEngine::layout(text_, wrap_options(), {available.width, std::numeric_limits<float>::infinity()});
        float h = 0;
        for (const auto& l : layout.lines()) h = std::max(h, l.y + l.height);
        return {available.width, std::max(h, lh)};
    }
    return {w, lh};
}

TextLayoutOptions TextVisual::wrap_options() const {
    TextLayoutOptions o;
    o.font_family = font_family();
    o.font_size = font_size();
    o.font_weight = font_weight;
    o.font_style = font_style;
    o.alignment = alignment;
    o.wrap = true;
    return o;
}

void TextVisual::render(DrawingContext& dc) {
    if (text_.empty()) return;
    const auto b = bounds();
    if (wrap && TextMeasurement::width(text_, {font_family(), font_size(), static_cast<float>(font_weight), font_style != FontStyle::Normal}) > b.width) {
        // One line at a time, as the layout engine broke it.
        const auto layout = TextLayoutEngine::layout(text_, wrap_options(), {b.width, std::numeric_limits<float>::infinity()});
        for (const auto& l : layout.lines())
            dc.text({b.x, b.y + l.y, b.width, l.height}, text_.substr(static_cast<std::size_t>(l.start), static_cast<std::size_t>(l.length)),
                    foreground(), font_size(), static_cast<float>(font_weight), font_family(), font_style != FontStyle::Normal);
        return;
    }
    dc.text(b, text_, foreground(), font_size(), static_cast<float>(font_weight),
            font_family(), font_style != FontStyle::Normal);
}

} // namespace iui
