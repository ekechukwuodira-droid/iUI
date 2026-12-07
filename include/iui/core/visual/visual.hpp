// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <any>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include "iui/core/base/event.hpp"
#include "iui/core/base/geometry.hpp"
#include "iui/core/input/types/input_types.hpp"
#include "iui/core/property/property.hpp"
#include "iui/core/rendering/drawing/drawing.hpp"

namespace iui {

class Cursor;

class Window;
struct TextLayoutOptions;

/// Base of everything on screen: tree, layout (measure/arrange), hit testing, dependency properties, rendering and input events.
/// Bounds are absolute window coordinates (DIPs). Containers own their children.
class Visual {
public:
    Visual();
    virtual ~Visual();
    Visual(const Visual&) = delete;
    Visual& operator=(const Visual&) = delete;

    // ---- inherited dependency properties
    static const TypedProperty<std::string>& font_family_property();
    static const TypedProperty<float>& font_size_property();
    static const TypedProperty<Color>& foreground_property();

    // ---- dependency property store
    std::any get_value(const DependencyProperty* p) const;
    template <class T>
    T get_value(const DependencyProperty* p) const {
        auto v = get_value(p);
        if (const T* ptr = std::any_cast<T>(&v)) return *ptr;
        return T{};
    }
    template <class T>
    T get_value(const TypedProperty<T>& p) const { return get_value<T>(p.get()); }

    void set_value(const DependencyProperty* p, std::any value);
    template <class T>
    void set_value(const TypedProperty<T>& p, T value) { set_value(p.get(), std::any(std::move(value))); }

    bool has_local_value(const DependencyProperty* p) const;
    std::any read_local_value(const DependencyProperty* p) const;
    void clear_value(const DependencyProperty* p);

    Event<const DependencyPropertyChangedEventArgs&> dependency_property_changed;

    // ---- tree
    Visual* parent() const { return parent_; }
    const std::vector<std::unique_ptr<Visual>>& children() const { return children_; }
    template <class T> T* add_child(std::unique_ptr<T> child) { T* raw = child.get(); attach(std::move(child), children_.size()); return raw; }
    template <class T> T* insert_child(std::size_t index, std::unique_ptr<T> child) { T* raw = child.get(); attach(std::move(child), index); return raw; }
    std::unique_ptr<Visual> remove_child(Visual* child);
    void clear_children();
    Visual* root();
    const Visual* root() const;
    Window* window();                    // the Window at the root of this tree, if any
    bool is_ancestor_of(const Visual* descendant) const;

    // ---- properties (width/height NaN = automatic)
    float width() const { return width_; }
    float height() const { return height_; }
    void set_width(float v) { if (width_ != v && !(is_nan(width_) && is_nan(v))) { width_ = v; invalidate_measure(); } }
    void set_height(float v) { if (height_ != v && !(is_nan(height_) && is_nan(v))) { height_ = v; invalidate_measure(); } }
    float min_width() const { return min_width_; }
    float max_width() const { return max_width_; }
    float min_height() const { return min_height_; }
    float max_height() const { return max_height_; }
    void set_min_width(float v) { min_width_ = v; invalidate_measure(); }
    void set_max_width(float v) { max_width_ = v; invalidate_measure(); }
    void set_min_height(float v) { min_height_ = v; invalidate_measure(); }
    void set_max_height(float v) { max_height_ = v; invalidate_measure(); }

    const Thickness& margin() const { return margin_; }
    void set_margin(Thickness m) { margin_ = m; invalidate_measure(); }
    HorizontalAlignment horizontal_alignment() const { return h_align_; }
    void set_horizontal_alignment(HorizontalAlignment a) { h_align_ = a; invalidate_arrange(); }
    VerticalAlignment vertical_alignment() const { return v_align_; }
    void set_vertical_alignment(VerticalAlignment a) { v_align_ = a; invalidate_arrange(); }

    Visibility visibility() const { return visibility_; }
    void set_visibility(Visibility v) {
        if (visibility_ != v) {
            visibility_ = v;
            visible_ = (v == Visibility::Visible);
            invalidate_measure();
        }
    }
    bool visible() const { return visible_; }
    void set_visible(bool v) {
        set_visibility(v ? Visibility::Visible : Visibility::Collapsed);
    }
    bool enabled() const { return enabled_; }
    void set_enabled(bool v) { if (enabled_ != v) { enabled_ = v; invalidate_render(); } }
    bool focusable() const { return focusable_; }
    void set_focusable(bool v) { focusable_ = v; }
    bool is_tab_stop() const { return is_tab_stop_; }
    void set_is_tab_stop(bool v) { is_tab_stop_ = v; }
    int tab_index() const { return tab_index_; }
    void set_tab_index(int v) { tab_index_ = v; }
    int z_index() const { return z_index_; }
    void set_z_index(int z) { z_index_ = z; invalidate_render(); }
    float opacity() const { return opacity_; }
    void set_opacity(float o) { opacity_ = std::clamp(o, 0.f, 1.f); invalidate_render(); }
    const Matrix& render_transform() const { return render_transform_; }
    void set_render_transform(const Matrix& m) { render_transform_ = m; invalidate_render(); }
    bool clip_to_bounds() const { return clip_; }
    void set_clip_to_bounds(bool v) { clip_ = v; invalidate_render(); }
    const std::optional<StandardCursor>& cursor() const { return cursor_; }
    void set_cursor(std::optional<StandardCursor> c);
    /// A picture cursor (ARGB pixels with a hotspot); when set it wins over cursor(). Null: none.
    const std::shared_ptr<Cursor>& custom_cursor() const { return custom_cursor_; }
    void set_custom_cursor(std::shared_ptr<Cursor> c);
    const std::string& name() const { return name_; }
    void set_name(std::string n) { name_ = std::move(n); }
    const std::any& tag() const { return tag_; }
    void set_tag(std::any t) { tag_ = std::move(t); }
    /// When false the visual is transparent to hit testing itself (its children still receive hits).
    bool hit_test_self() const { return hit_test_self_; }
    void set_hit_test_self(bool v) { hit_test_self_ = v; }
    /// When false neither this visual nor its children receive hits.
    bool is_hit_test_visible() const { return hit_test_visible_; }
    void set_is_hit_test_visible(bool v) { hit_test_visible_ = v; }
    bool is_pointer_over() const { return pointer_over_; }
    bool is_focused() const { return focused_; }

    // ---- layout
    const Rect& bounds() const { return bounds_; }
    const Size& desired_size() const { return desired_; }
    void measure(Size available);
    void arrange(const Rect& r);
    void invalidate_measure();
    void invalidate_arrange();
    void invalidate_render();
    bool is_measure_valid() const { return measure_valid_; }
    bool is_arrange_valid() const { return arrange_valid_; }

    /// Deepest visible visual containing the point (children in z order, last drawn first).
    Visual* hit_test(Point p);

    // ---- rendering / animation
    virtual void render(DrawingContext&) {}
    virtual bool wants_tick() const { return false; }
    virtual void tick(double /*delta_seconds*/) {}

    // ---- input events (raised by InputManager)
    Event<PointerEventArgs&> preview_pointer_pressed, preview_pointer_moved, preview_pointer_released;
    Event<PointerEventArgs&> pointer_pressed, pointer_moved, pointer_released, pointer_wheel;
    Event<> pointer_entered, pointer_exited, pointer_capture_lost, got_focus, lost_focus;
    Event<KeyEventArgs&> preview_key_down, key_down, key_up;
    Event<TextInputEventArgs&> text_input;

protected:
    virtual Size measure_core(Size available);
    virtual void arrange_core(const Rect& r);
    virtual void on_property_changed(const DependencyPropertyChangedEventArgs&) {}
    /// A descendant (or this) asked to be repainted. The Window overrides this to schedule a frame.
    virtual void on_descendant_render_invalidated(Visual& source) { (void)source; }
    virtual void on_descendant_cursor_changed(Visual& source) { (void)source; }

private:
    friend class InputManager;
    friend class FocusManager;
    void attach(std::unique_ptr<Visual> child, std::size_t index);
    void propagate_inherited(const DependencyProperty* p);

    Visual* parent_ = nullptr;
    std::vector<std::unique_ptr<Visual>> children_;
    std::unordered_map<const DependencyProperty*, std::any> properties_;
    float width_ = kNaN, height_ = kNaN;
    float min_width_ = 0.f, max_width_ = std::numeric_limits<float>::infinity();
    float min_height_ = 0.f, max_height_ = std::numeric_limits<float>::infinity();
    Thickness margin_{};
    HorizontalAlignment h_align_ = HorizontalAlignment::Stretch;
    VerticalAlignment v_align_ = VerticalAlignment::Stretch;
    Visibility visibility_ = Visibility::Visible;
    bool hit_test_self_ = true;
    bool hit_test_visible_ = true;
    bool visible_ = true, enabled_ = true, focusable_ = false, is_tab_stop_ = true, clip_ = false;
    bool measure_valid_ = false, arrange_valid_ = false;
    bool pointer_over_ = false, focused_ = false;
    int tab_index_ = 0;
    int z_index_ = 0;
    float opacity_ = 1.f;
    Matrix render_transform_{};
    std::optional<StandardCursor> cursor_;
    std::shared_ptr<Cursor> custom_cursor_;
    std::string name_;
    std::any tag_;
    Rect bounds_{};
    Size desired_{};
    Size last_available_{kNaN, kNaN};
};

/// A visual that takes part in focus, styling, theming and interaction.
class Control : public Visual {
public:
    Control() { set_focusable(true); }

    Color background() const { return background_; }
    void set_background(Color c) { if (background_ != c) { background_ = c; invalidate_render(); } }
    Color foreground() const { return get_value(foreground_property()); }
    void set_foreground(Color c) { set_value(foreground_property(), c); }
    Color border_brush() const { return border_brush_; }
    void set_border_brush(Color c) { if (border_brush_ != c) { border_brush_ = c; invalidate_render(); } }
    float border_thickness() const { return border_thickness_; }
    void set_border_thickness(float t) { if (border_thickness_ != t) { border_thickness_ = t; invalidate_measure(); } }
    float corner_radius() const { return corner_radius_; }
    void set_corner_radius(float r) { if (corner_radius_ != r) { corner_radius_ = r; invalidate_render(); } }
    const Thickness& padding() const { return padding_; }
    void set_padding(Thickness p) { padding_ = p; invalidate_measure(); }
    std::string font_family() const { return get_value(font_family_property()); }
    void set_font_family(std::string f) { set_value(font_family_property(), std::move(f)); }
    float font_size() const { return get_value(font_size_property()); }
    void set_font_size(float s) { set_value(font_size_property(), s); }
    FontWeight font_weight() const { return font_weight_; }
    void set_font_weight(FontWeight w) { if (font_weight_ != w) { font_weight_ = w; invalidate_measure(); } }
    FontStyle font_style() const { return font_style_; }
    void set_font_style(FontStyle s) { if (font_style_ != s) { font_style_ = s; invalidate_measure(); } }

    /// Optional access-key invocation (e.g., Button::perform_click).
    virtual void invoke_access_key() {}

private:
    Color background_ = 0;
    Color border_brush_ = 0;
    float border_thickness_ = 0.f;
    float corner_radius_ = 0.f;
    Thickness padding_{};
    FontWeight font_weight_ = FontWeight::Normal;
    FontStyle font_style_ = FontStyle::Normal;
};

using ContainerVisual = Visual;

/// Stacks children along one axis.
class StackPanel : public Visual {
public:
    enum class Orientation { Vertical, Horizontal };
    explicit StackPanel(Orientation o = Orientation::Vertical, float spacing = 0) : orientation_(o), spacing_(spacing) {}
    explicit StackPanel(iui::Orientation o, float spacing = 0)
        : orientation_(o == iui::Orientation::Horizontal ? Orientation::Horizontal : Orientation::Vertical), spacing_(spacing) {}

    Orientation orientation() const { return orientation_; }
    void set_orientation(Orientation o) { if (orientation_ != o) { orientation_ = o; invalidate_measure(); } }
    void set_orientation(iui::Orientation o) {
        set_orientation(o == iui::Orientation::Horizontal ? Orientation::Horizontal : Orientation::Vertical);
    }
    float spacing() const { return spacing_; }
    void set_spacing(float s) { if (spacing_ != s) { spacing_ = s; invalidate_measure(); } }

protected:
    Size measure_core(Size available) override;
    void arrange_core(const Rect& r) override;
private:
    Orientation orientation_;
    float spacing_;
};

/// A solid rectangle (handy as a placeholder, divider or colour swatch).
class RectangleVisual : public Visual {
public:
    Color fill = 0, stroke = 0;
    float stroke_thickness = 1, corner_radius = 0;
    void render(DrawingContext& dc) override;
protected:
    Size measure_core(Size available) override;
};

/// A text leaf visual.
class TextVisual : public Visual {
public:
    explicit TextVisual(std::string t = {}) : text_(std::move(t)) {}
    const std::string& text() const { return text_; }
    void set_text(std::string t) { if (text_ != t) { text_ = std::move(t); invalidate_measure(); } }
    std::string font_family() const { return get_value(font_family_property()); }
    void set_font_family(std::string f) { set_value(font_family_property(), std::move(f)); }
    float font_size() const { return get_value(font_size_property()); }
    void set_font_size(float s) { set_value(font_size_property(), s); }
    Color foreground() const { return get_value(foreground_property()); }
    void set_foreground(Color c) { set_value(foreground_property(), c); }
    FontWeight font_weight = FontWeight::Normal;
    FontStyle font_style = FontStyle::Normal;
    TextAlignment alignment = TextAlignment::Left;
    bool wrap = false;

    void render(DrawingContext& dc) override;
protected:
    Size measure_core(Size available) override;
private:
    TextLayoutOptions wrap_options() const;
    std::string text_;
};

} // namespace iui
