// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include "iui/core/controls/overlays/overlays.hpp"
#include <any>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>
#include "iui/core/base/event.hpp"
#include "iui/core/base/geometry.hpp"
#include "iui/core/controls/basic/basic.hpp"
#include "iui/core/controls/range/range.hpp"
#include "iui/core/rendering/drawing/drawing.hpp"

namespace iui::publishing {

/// Pure colour space conversions (RGB, HSV, device-naive CMYK, Hex).
struct ColorMath {
    static std::tuple<std::uint8_t, std::uint8_t, std::uint8_t> rgb(Color argb) {
        return {color_r(argb), color_g(argb), color_b(argb)};
    }
    static Color from_rgb(std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a = 255) {
        return argb(a, r, g, b);
    }
    static std::uint8_t alpha(Color c) { return color_a(c); }

    static std::tuple<double, double, double> to_hsv(Color argb);
    static Color from_hsv(double h, double s, double v, std::uint8_t alpha = 255);
    static std::tuple<double, double, double, double> to_cmyk(Color argb);
    static Color from_cmyk(double c, double m, double y, double k, std::uint8_t alpha = 255);
    static std::string to_hex(Color argb);
    static bool try_parse_hex(std::string_view s, Color& out);
};

/// Shared drawing helpers for colour chips: rounded paths, checkerboards, swatches, perceived brightness.
struct ColorDrawing {
    static std::string round_rect_path(const Rect& r, float radius);
    static void checker(DrawingContext& dc, const Rect& r, float cell);
    static void swatch(DrawingContext& dc, const Rect& r, Color argb, bool spot = false,
                       bool hover = false, bool selected = false, float radius = 4.f, bool tiled = false);
    static int luma(Color argb);
};

/// Colour channel slider with gradient track and round thumb.
class ColorSlider final : public Control {
public:
    ColorSlider();

    double value() const { return value_; }
    void set_value(double v) { set_value_impl(v, false); }
    void set_from_user(double v) { set_value_impl(v, true); }
    void raise_drag_ended() { drag_ended.emit(); }

    double step = 0.01;
    std::function<Color(double)> color_at = [](double t) { return ColorMath::from_hsv(0.0, 0.0, t); };
    bool checkered = false;

    Event<double> value_changed;
    Event<> drag_ended;

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    void set_value_impl(double v, bool raise);
    Rect track() const;
    void pick(Point p);

    double value_ = 0.0;
    bool dragging_ = false;
};

struct SwatchItem {
    Color argb = 0;
    std::string name;
    std::any tag;
    bool is_spot = false;
    bool is_none() const { return (argb >> 24) == 0; }
};

struct SwatchEventArgs {
    int index = -1;
    SwatchItem item;
    PointerButton button = PointerButton::None;
    int click_count = 1;
};

/// Wrapping grid of rounded colour swatches.
class SwatchGrid final : public Control, public IToolTipProvider {
public:
    SwatchGrid();

    float swatch_size = 18.f;
    float gap = 4.f;
    float corner_radius = 4.f;

    float full_height(float width) const;
    const std::vector<SwatchItem>& items() const { return items_; }
    void set_items(std::vector<SwatchItem> items);

    int selected_index() const { return selected_; }
    void set_selected_index(int idx);
    const SwatchItem* selected() const;

    Event<const SwatchEventArgs&> swatch_clicked;
    Event<const SwatchItem*> hover_changed;

    void scroll_by(float delta);
    Rect swatch_rect(int index) const;
    int index_at(Point p) const;
    std::optional<std::string> tooltip_at(Point p) const override;

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    int columns() const;
    float rows_height() const;

    std::vector<SwatchItem> items_;
    int hover_ = -1;
    int selected_ = -1;
    float scroll_ = 0.f;
};

/// Side-by-side old/new colour comparison chip.
class ColorCompareChip final : public Control {
public:
    Color old_color() const { return old_; }
    void set_old_color(Color c) { old_ = c; invalidate_render(); }
    Color new_color() const { return new_; }
    void set_new_color(Color c) { new_ = c; invalidate_render(); }

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    Color old_ = 0, new_ = 0;
};

/// Hue/saturation wheel with brightness control.
class ColorWheel final : public Control {
public:
    ColorWheel();

    Color color() const { return ColorMath::from_hsv(h_, s_, v_); }
    void set_color(Color c);
    double brightness() const { return v_; }
    void set_brightness(double v);

    Event<Color> color_changed;

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    std::pair<Point, float> wheel_geometry() const;
    void pick(Point p);

    double h_ = 0.0, s_ = 0.0, v_ = 1.0;
    bool dragging_ = false;
};

struct ColorSwatch {
    Color argb = 0;
    std::string name;
    bool is_none() const { return (argb >> 24) == 0; }
};

struct PaletteColorEventArgs {
    ColorSwatch swatch;
    bool is_outline = false;
    bool ctrl = false;   // Ctrl held: mix the colour into the current one (CorelDRAW) instead of replacing it
};

/// CorelDRAW-style palette strip: left-click fill, right-click outline, expand button for full grid.
class ColorPalette final : public Control, public IToolTipProvider {
public:
    static constexpr const char* kExpandToolTip = "Show all colours";
    static constexpr float kExpandButtonSize = 16.f;

    explicit ColorPalette(std::vector<ColorSwatch> swatches = {});

    const std::vector<ColorSwatch>& swatches() const { return swatches_; }
    void set_swatches(std::vector<ColorSwatch> swatches);
    Orientation orientation = Orientation::Vertical;
    float swatch_size = 20.f;
    float corner_radius = 1.5f;
    bool show_expand_button = true;
    float scroll_offset() const { return scroll_; }
    bool is_all_colors_open() const { return all_open_; }

    Event<const PaletteColorEventArgs&> color_chosen;
    Event<> all_colors_opened;

    void scroll_by(float delta);
    Rect swatch_area() const;
    Rect expand_button_rect() const;
    Rect swatch_rect(int i) const;
    int index_at(Point p) const;
    std::optional<std::string> tooltip_at(Point p) const override;
    /// The hover text for swatch i (its name and colour values); unset: name, RGB and hex.
    std::function<std::optional<std::string>(int)> describe_swatch;
    void open_all_colors();
    void close_all_colors();

    static std::vector<ColorSwatch> default_palette();

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    float extent() const { return static_cast<float>(swatches_.size()) * swatch_size; }
    float button_space() const { return show_expand_button ? kExpandButtonSize : 0.f; }
    float length() const { return (orientation == Orientation::Vertical ? bounds().height : bounds().width) - button_space(); }

    std::vector<ColorSwatch> swatches_;
    int hover_ = -1;
    float scroll_ = 0.f;
    bool all_open_ = false;
};

/// Saturation/value square plus hue strip (colour mixer view).
class ColorMixer final : public Control {
public:
    static constexpr int kCells = 24;
    float hue_strip_width = 18.f;

    ColorMixer();

    Color color() const { return ColorMath::from_hsv(h_, s_, v_); }
    void set_color(Color c);
    double hue() const { return h_; }
    double saturation() const { return s_; }
    double value() const { return v_; }

    Rect square_rect() const { return {bounds().x, bounds().y, std::max(0.f, bounds().width - hue_strip_width - 6.f), bounds().height}; }
    Rect hue_rect() const { return {bounds().right() - hue_strip_width, bounds().y, hue_strip_width, bounds().height}; }

    Event<Color> color_changed;
    void pick(Point p);
    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    double h_ = 0.0, s_ = 1.0, v_ = 1.0;
    int drag_ = 0;
};

} // namespace iui::publishing
