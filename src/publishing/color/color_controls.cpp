// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/publishing/color/color_controls.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "iui/core/styling/theme/theme.hpp"

namespace iui::publishing {

namespace {
constexpr double kPi = 3.14159265358979323846;
std::uint8_t to_byte(double v) { return static_cast<std::uint8_t>(std::clamp(std::lround(v * 255.0), 0L, 255L)); }
} // namespace

// ----------------------------------------------------------------------------- ColorMath

std::tuple<double, double, double> ColorMath::to_hsv(Color c) {
    auto [r8, g8, b8] = rgb(c);
    double r = r8 / 255.0, g = g8 / 255.0, b = b8 / 255.0;
    double mx = std::max({r, g, b}), mn = std::min({r, g, b}), d = mx - mn;
    double h = 0.0;
    if (d > 1e-12) {
        if (mx == r) h = 60.0 * std::fmod((g - b) / d, 6.0);
        else if (mx == g) h = 60.0 * ((b - r) / d + 2.0);
        else h = 60.0 * ((r - g) / d + 4.0);
    }
    if (h < 0.0) h += 360.0;
    return {h, mx <= 0.0 ? 0.0 : d / mx, mx};
}

Color ColorMath::from_hsv(double h, double s, double v, std::uint8_t a) {
    h = std::fmod(std::fmod(h, 360.0) + 360.0, 360.0);
    s = std::clamp(s, 0.0, 1.0);
    v = std::clamp(v, 0.0, 1.0);
    double c = v * s;
    double x = c * (1.0 - std::fabs(std::fmod(h / 60.0, 2.0) - 1.0));
    double m = v - c;
    double r = 0, g = 0, b = 0;
    if (h < 60.0) { r = c; g = x; }
    else if (h < 120.0) { r = x; g = c; }
    else if (h < 180.0) { g = c; b = x; }
    else if (h < 240.0) { g = x; b = c; }
    else if (h < 300.0) { r = x; b = c; }
    else { r = c; b = x; }
    return from_rgb(to_byte(r + m), to_byte(g + m), to_byte(b + m), a);
}

std::tuple<double, double, double, double> ColorMath::to_cmyk(Color c) {
    auto [r8, g8, b8] = rgb(c);
    double r = r8 / 255.0, g = g8 / 255.0, b = b8 / 255.0;
    double k = 1.0 - std::max({r, g, b});
    if (k >= 1.0 - 1e-12) return {0.0, 0.0, 0.0, 100.0};
    return {(1.0 - r - k) / (1.0 - k) * 100.0,
            (1.0 - g - k) / (1.0 - k) * 100.0,
            (1.0 - b - k) / (1.0 - k) * 100.0,
            k * 100.0};
}

Color ColorMath::from_cmyk(double c, double m, double y, double k, std::uint8_t a) {
    double C = std::clamp(c, 0.0, 100.0) / 100.0;
    double M = std::clamp(m, 0.0, 100.0) / 100.0;
    double Y = std::clamp(y, 0.0, 100.0) / 100.0;
    double K = std::clamp(k, 0.0, 100.0) / 100.0;
    return from_rgb(to_byte((1.0 - C) * (1.0 - K)),
                    to_byte((1.0 - M) * (1.0 - K)),
                    to_byte((1.0 - Y) * (1.0 - K)), a);
}

std::string ColorMath::to_hex(Color c) {
    auto [r, g, b] = rgb(c);
    char buf[16];
    std::snprintf(buf, sizeof buf, "#%02X%02X%02X", r, g, b);
    return buf;
}

bool ColorMath::try_parse_hex(std::string_view s, Color& out) {
    out = 0;
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
    if (!s.empty() && s.front() == '#') s.remove_prefix(1);
    std::string t(s);
    if (t.size() == 3) {
        std::string exp;
        for (char ch : t) { exp.push_back(ch); exp.push_back(ch); }
        t = std::move(exp);
    }
    if (t.size() != 6 && t.size() != 8) return false;
    for (char ch : t) if (!std::isxdigit(static_cast<unsigned char>(ch))) return false;
    unsigned long v = std::strtoul(t.c_str(), nullptr, 16);
    out = (t.size() == 6) ? (0xFF000000u | static_cast<Color>(v)) : static_cast<Color>(v);
    return true;
}

// ----------------------------------------------------------------------------- ColorDrawing

std::string ColorDrawing::round_rect_path(const Rect& r, float radius) {
    float k = std::min(radius, std::min(r.width, r.height) * 0.5f);
    return PathData()
        .move_to(r.x + k, r.y).line_to(r.right() - k, r.y).quad_to(r.right(), r.y, r.right(), r.y + k)
        .line_to(r.right(), r.bottom() - k).quad_to(r.right(), r.bottom(), r.right() - k, r.bottom())
        .line_to(r.x + k, r.bottom()).quad_to(r.x, r.bottom(), r.x, r.bottom() - k)
        .line_to(r.x, r.y + k).quad_to(r.x, r.y, r.x + k, r.y).close().str();
}

void ColorDrawing::checker(DrawingContext& dc, const Rect& r, float cell) {
    dc.fill_rect(r, 0xFFFFFFFFu);
    for (int y = 0; static_cast<float>(y) * cell < r.height; ++y) {
        for (int x = (y & 1); static_cast<float>(x) * cell < r.width; x += 2) {
            dc.fill_rect({r.x + x * cell, r.y + y * cell,
                          std::min(cell, r.width - x * cell), std::min(cell, r.height - y * cell)},
                         0xFFE3E6EAu);
        }
    }
}

int ColorDrawing::luma(Color argb) {
    return static_cast<int>((static_cast<int>(color_r(argb)) * 299 +
                             static_cast<int>(color_g(argb)) * 587 +
                             static_cast<int>(color_b(argb)) * 114) / 1000);
}

void ColorDrawing::swatch(DrawingContext& dc, const Rect& in_r, Color argb, bool spot,
                          bool hover, bool selected, float radius, bool tiled) {
    Rect r = in_r;
    if (hover && !tiled) {
        Rect lift{r.x - 1.f, r.y - 1.f, r.width + 2.f, r.height + 2.f};
        dc.fill_rect({lift.x, lift.y + 1.f, lift.width, lift.height}, 0x2A000000u, 1.f, radius + 1.f);
        r = lift;
    }
    if ((argb >> 24) == 0) {
        dc.fill_rect(r, 0xFFFFFFFFu, 1.f, radius);
        float inset = std::min(4.f, std::min(r.width, r.height) * 0.25f);
        dc.line({r.x + inset, r.bottom() - inset}, {r.right() - inset, r.y + inset}, 0xFFE5484Du, 1.4f);
    } else {
        if ((argb >> 24) != 255) {
            if (radius > 0.f) dc.push_clip_path(round_rect_path(r, radius), {}, FillRule::NonZero);
            else dc.push_clip(r);
            checker(dc, r, 4.f);
            if (radius > 0.f) dc.pop_clip_path(); else dc.pop_clip();
        }
        dc.fill_rect(r, argb, 1.f, radius);
    }
    bool light = (argb >> 24) == 0 || luma(argb) > 200;
    dc.stroke_rect(r, tiled ? (light ? 0x33000000u : 0x1F000000u) : (light ? 0x40000000u : 0x26000000u), 1.f, radius);
    if (spot) dc.fill_ellipse({r.right() - 7.f, r.bottom() - 7.f, 4.f, 4.f}, luma(argb) > 140 ? 0xFF1F2328u : 0xFFFFFFFFu);
    if (selected) {
        if (tiled) {
            dc.stroke_rect(r, ProTheme::accent, 2.f, radius);
            dc.stroke_rect({r.x + 2.f, r.y + 2.f, r.width - 4.f, r.height - 4.f}, 0xFFFFFFFFu, 1.f, std::max(0.f, radius - 1.f));
        } else {
            dc.stroke_rect({r.x - 2.5f, r.y - 2.5f, r.width + 5.f, r.height + 5.f}, ProTheme::accent, 1.6f, radius + 2.f);
        }
    } else if (hover) {
        if (tiled) {
            dc.stroke_rect(r, 0xFF1F2328u, 1.f, radius);
            dc.stroke_rect({r.x + 1.f, r.y + 1.f, r.width - 2.f, r.height - 2.f}, 0xE6FFFFFFu, 1.f, std::max(0.f, radius - 1.f));
        } else {
            dc.stroke_rect(r, 0xCCFFFFFFu, 1.f, radius);
        }
    }
}

// ----------------------------------------------------------------------------- ColorSlider

ColorSlider::ColorSlider() {
    pointer_pressed.connect([this](PointerEventArgs& e) {
        if (e.button != PointerButton::Left || !enabled()) return;
        dragging_ = true; pick(e.position); e.handled = true;
    });
    pointer_moved.connect([this](PointerEventArgs& e) {
        if (dragging_ && e.buttons != PointerButtons::None) pick(e.position);
    });
    pointer_released.connect([this](PointerEventArgs&) {
        if (dragging_) { dragging_ = false; drag_ended.emit(); }
    });
    pointer_wheel.connect([this](PointerEventArgs& e) {
        if (!enabled() || e.wheel_delta == 0) return;
        set_value_impl(value_ + (e.wheel_delta > 0 ? 1.0 : -1.0) * step, true);
        e.handled = true;
    });
}

void ColorSlider::set_value_impl(double v, bool raise) {
    v = std::clamp(v, 0.0, 1.0);
    if (std::fabs(v - value_) < 1e-12) return;
    value_ = v;
    invalidate_render();
    if (raise) value_changed.emit(v);
}

Rect ColorSlider::track() const {
    return {bounds().x + 7.f, bounds().y + std::round((bounds().height - 8.f) * 0.5f),
            std::max(1.f, bounds().width - 14.f), 8.f};
}

void ColorSlider::pick(Point p) {
    Rect t = track();
    set_value_impl((p.x - t.x) / t.width, true);
}

Size ColorSlider::measure_core(Size) {
    return {is_nan(width()) ? 160.f : width(), is_nan(height()) ? 18.f : height()};
}

void ColorSlider::render(DrawingContext& dc) {
    Rect t = track();
    if (checkered) ColorDrawing::checker(dc, t, 4.f);
    constexpr int slices = 48;
    float w = t.width / slices;
    dc.push_clip_path(ColorDrawing::round_rect_path(t, 4.f), {}, FillRule::NonZero);
    for (int i = 0; i < slices; ++i)
        dc.fill_rect({t.x + i * w, t.y, w + 0.6f, t.height}, color_at((i + 0.5) / slices));
    dc.pop_clip_path();
    dc.stroke_rect(t, 0x22000000u, 1.f, 4.f);
    float x = t.x + static_cast<float>(value_) * t.width;
    Rect thumb{x - 6.f, t.y + t.height * 0.5f - 6.f, 12.f, 12.f};
    dc.fill_ellipse({thumb.x, thumb.y + 1.f, 12.f, 12.f}, 0x33000000u);
    dc.fill_ellipse(thumb, enabled() ? 0xFFFFFFFFu : 0xFFE6E8EBu);
    dc.stroke_ellipse(thumb, dragging_ ? ProTheme::accent : 0xFF8C939Cu, 1.f);
    dc.fill_ellipse({x - 3.f, thumb.y + 3.f, 6.f, 6.f}, color_at(value_) | 0xFF000000u);
}

// ----------------------------------------------------------------------------- SwatchGrid

SwatchGrid::SwatchGrid() {
    pointer_pressed.connect([this](PointerEventArgs& e) {
        int i = index_at(e.position);
        if (i < 0) return;
        if (e.button == PointerButton::Left) set_selected_index(i);
        SwatchEventArgs args{i, items_[static_cast<std::size_t>(i)], e.button, e.click_count};
        swatch_clicked.emit(args);
        e.handled = true;
    });
    pointer_moved.connect([this](PointerEventArgs& e) {
        int i = index_at(e.position);
        if (i != hover_) {
            hover_ = i;
            invalidate_render();
            hover_changed.emit(i >= 0 ? &items_[static_cast<std::size_t>(i)] : nullptr);
        }
    });
    pointer_exited.connect([this] {
        if (hover_ != -1) { hover_ = -1; invalidate_render(); hover_changed.emit(nullptr); }
    });
    pointer_wheel.connect([this](PointerEventArgs& e) {
        scroll_by(-static_cast<float>(e.wheel_delta) / 120.f * (swatch_size + gap));
        e.handled = true;
    });
}

void SwatchGrid::set_items(std::vector<SwatchItem> items) {
    items_ = std::move(items);
    scroll_ = 0.f;
    if (selected_ >= static_cast<int>(items_.size())) selected_ = -1;
    invalidate_measure();
    invalidate_render();
}

void SwatchGrid::set_selected_index(int idx) {
    if (selected_ != idx) { selected_ = idx; invalidate_render(); }
}

const SwatchItem* SwatchGrid::selected() const {
    return (selected_ >= 0 && selected_ < static_cast<int>(items_.size())) ? &items_[static_cast<std::size_t>(selected_)] : nullptr;
}

int SwatchGrid::columns() const {
    return std::max(1, static_cast<int>((bounds().width - 4.f + gap) / (swatch_size + gap)));
}

float SwatchGrid::rows_height() const {
    return std::ceil(static_cast<float>(items_.size()) / static_cast<float>(columns())) * (swatch_size + gap) + 4.f;
}

float SwatchGrid::full_height(float w) const {
    int cols = std::max(1, static_cast<int>((w - 4.f + gap) / (swatch_size + gap)));
    return std::ceil(static_cast<float>(items_.size()) / static_cast<float>(cols)) * (swatch_size + gap) - gap + 4.f;
}

void SwatchGrid::scroll_by(float d) {
    float mx = std::max(0.f, rows_height() - bounds().height);
    float s = std::clamp(scroll_ + d, 0.f, mx);
    if (s != scroll_) { scroll_ = s; invalidate_render(); }
}

Rect SwatchGrid::swatch_rect(int i) const {
    int c = columns();
    return {bounds().x + 2.f + static_cast<float>(i % c) * (swatch_size + gap),
            bounds().y + 2.f + static_cast<float>(i / c) * (swatch_size + gap) - scroll_,
            swatch_size, swatch_size};
}

int SwatchGrid::index_at(Point p) const {
    if (!bounds().contains(p)) return -1;
    for (int i = 0; i < static_cast<int>(items_.size()); ++i) {
        Rect r = swatch_rect(i);
        if (p.x >= r.x - gap * 0.5f && p.x < r.right() + gap * 0.5f &&
            p.y >= r.y - gap * 0.5f && p.y < r.bottom() + gap * 0.5f) return i;
    }
    return -1;
}

std::optional<std::string> SwatchGrid::tooltip_at(Point p) const {
    int i = index_at(p);
    if (i < 0) return std::nullopt;
    const auto& s = items_[static_cast<std::size_t>(i)];
    if ((s.argb >> 24) == 0) return s.name.empty() ? std::optional<std::string>("No colour") : std::optional<std::string>(s.name);
    char buf[96];
    const unsigned r = (s.argb >> 16) & 0xFFu, g = (s.argb >> 8) & 0xFFu, b = s.argb & 0xFFu;
    std::snprintf(buf, sizeof buf, "R %u  G %u  B %u   #%02X%02X%02X", r, g, b, r, g, b);
    return s.name.empty() ? std::string(buf) : s.name + "\n" + buf;
}

Size SwatchGrid::measure_core(Size available) {
    float w = is_nan(width()) ? std::min(is_finite(available.width) ? available.width : 10.f * (swatch_size + gap), 10.f * (swatch_size + gap)) : width();
    int cols = std::max(1, static_cast<int>((w - 4.f + gap) / (swatch_size + gap)));
    float h = std::ceil(static_cast<float>(items_.size()) / static_cast<float>(cols)) * (swatch_size + gap) + 4.f;
    float mh = is_nan(height()) ? std::min(is_finite(available.height) ? available.height : std::max(swatch_size + 8.f, h), std::max(swatch_size + 8.f, h)) : height();
    return {w, mh};
}

void SwatchGrid::render(DrawingContext& dc) {
    dc.push_clip(bounds());
    bool tiled = gap <= 0.5f;
    for (int i = 0; i < static_cast<int>(items_.size()); ++i) {
        Rect r = swatch_rect(i);
        if (r.bottom() < bounds().y || r.y > bounds().bottom()) continue;
        bool marked = (i == hover_ || i == selected_);
        if (tiled && marked) continue;
        ColorDrawing::swatch(dc, r, items_[static_cast<std::size_t>(i)].argb,
                             items_[static_cast<std::size_t>(i)].is_spot, i == hover_, i == selected_, corner_radius, tiled);
    }
    if (tiled) {
        for (int i : {selected_, hover_}) {
            if (i >= 0 && i < static_cast<int>(items_.size())) {
                ColorDrawing::swatch(dc, swatch_rect(i), items_[static_cast<std::size_t>(i)].argb,
                                     items_[static_cast<std::size_t>(i)].is_spot, i == hover_, i == selected_, corner_radius, true);
            }
        }
    }
    dc.pop_clip();
}

// ----------------------------------------------------------------------------- ColorCompareChip

Size ColorCompareChip::measure_core(Size) {
    return {is_nan(width()) ? 120.f : width(), is_nan(height()) ? 28.f : height()};
}

void ColorCompareChip::render(DrawingContext& dc) {
    Rect b = bounds();
    dc.push_clip_path(ColorDrawing::round_rect_path(b, 5.f), {}, FillRule::NonZero);
    ColorDrawing::checker(dc, b, 5.f);
    auto draw_half = [&](const Rect& r, Color c) {
        if ((c >> 24) == 0) {
            dc.fill_rect(r, 0xFFFFFFFFu);
            dc.line({r.x + 4.f, r.bottom() - 4.f}, {r.right() - 4.f, r.y + 4.f}, 0xFFE5484Du, 1.5f);
        } else {
            dc.fill_rect(r, c);
        }
    };
    draw_half({b.x, b.y, b.width * 0.5f, b.height}, old_);
    draw_half({b.x + b.width * 0.5f, b.y, b.width - b.width * 0.5f, b.height}, new_);
    dc.pop_clip_path();
    dc.stroke_rect(b, 0x33000000u, 1.f, 5.f);
}

// ----------------------------------------------------------------------------- ColorWheel

ColorWheel::ColorWheel() {
    pointer_pressed.connect([this](PointerEventArgs& e) {
        if (e.button != PointerButton::Left) return;
        dragging_ = true; pick(e.position); e.handled = true;
    });
    pointer_moved.connect([this](PointerEventArgs& e) {
        if (dragging_ && e.buttons != PointerButtons::None) pick(e.position);
    });
    pointer_released.connect([this](PointerEventArgs&) { dragging_ = false; });
}

void ColorWheel::set_color(Color c) {
    auto [h, s, v] = ColorMath::to_hsv(c);
    if (s > 0.0 && v > 0.0) h_ = h;
    s_ = s; v_ = v;
    invalidate_render();
}

void ColorWheel::set_brightness(double v) {
    v_ = std::clamp(v, 0.0, 1.0);
    invalidate_render();
}

std::pair<Point, float> ColorWheel::wheel_geometry() const {
    float r = std::min(bounds().width, bounds().height) * 0.5f - 2.f;
    return {{bounds().center_x(), bounds().center_y()}, r};
}

void ColorWheel::pick(Point p) {
    auto [c, r] = wheel_geometry();
    if (r <= 0.f) return;
    double dx = p.x - c.x, dy = p.y - c.y;
    s_ = std::clamp(std::sqrt(dx * dx + dy * dy) / r, 0.0, 1.0);
    h_ = std::fmod(std::atan2(-dy, dx) * 180.0 / kPi + 360.0, 360.0);
    invalidate_render();
    color_changed.emit(color());
}

Size ColorWheel::measure_core(Size) {
    float s = is_nan(width()) ? 170.f : width();
    return {s, is_nan(height()) ? s : height()};
}

void ColorWheel::render(DrawingContext& dc) {
    auto [c, r] = wheel_geometry();
    if (r <= 0.f) return;
    constexpr int wedges = 72, rings = 10;
    for (int ring = rings - 1; ring >= 0; --ring) {
        float r1 = r * static_cast<float>(ring + 1) / rings;
        for (int w = 0; w < wedges; ++w) {
            double a0 = 2.0 * kPi * w / wedges, a1 = 2.0 * kPi * (w + 1.3) / wedges;
            std::string d = PathData().move_to(c.x, c.y)
                .line_to(c.x + r1 * static_cast<float>(std::cos(a0)), c.y - r1 * static_cast<float>(std::sin(a0)))
                .line_to(c.x + r1 * static_cast<float>(std::cos(a1)), c.y - r1 * static_cast<float>(std::sin(a1)))
                .close().str();
            dc.fill_path(d, ColorMath::from_hsv((w + 0.5) * 360.0 / wedges, (ring + 0.5) / rings, v_), {}, 1.f, FillRule::NonZero);
        }
    }
    dc.stroke_ellipse({c.x - r, c.y - r, 2.f * r, 2.f * r}, 0x33000000u, 1.f);
    double a = h_ * kPi / 180.0;
    float px = c.x + static_cast<float>(s_ * r * std::cos(a));
    float py = c.y - static_cast<float>(s_ * r * std::sin(a));
    dc.stroke_ellipse({px - 6.f, py - 6.f, 12.f, 12.f}, 0xFFFFFFFFu, 2.5f);
    dc.stroke_ellipse({px - 6.f, py - 6.f, 12.f, 12.f}, 0xFF1F2328u, 1.f);
}

// ----------------------------------------------------------------------------- ColorPalette

ColorPalette::ColorPalette(std::vector<ColorSwatch> swatches)
    : swatches_(swatches.empty() ? default_palette() : std::move(swatches)) {
    pointer_pressed.connect([this](PointerEventArgs& e) {
        if (show_expand_button && expand_button_rect().contains(e.position)) {
            e.handled = true;
            if (e.button == PointerButton::Left) open_all_colors();
            return;
        }
        int i = index_at(e.position);
        if (i < 0) return;
        e.handled = true;
        if (e.button == PointerButton::Left) color_chosen.emit({swatches_[static_cast<std::size_t>(i)], false, e.ctrl});
        else if (e.button == PointerButton::Right) color_chosen.emit({swatches_[static_cast<std::size_t>(i)], true, e.ctrl});
    });
    pointer_moved.connect([this](PointerEventArgs& e) {
        int i = (show_expand_button && expand_button_rect().contains(e.position)) ? -2 : index_at(e.position);
        if (i != hover_) { hover_ = i; invalidate_render(); }
    });
    pointer_exited.connect([this] { hover_ = -1; invalidate_render(); });
    pointer_wheel.connect([this](PointerEventArgs& e) {
        scroll_by(-static_cast<float>(e.wheel_delta) / 120.f * swatch_size * 2.f);
        e.handled = true;
    });
}

void ColorPalette::set_swatches(std::vector<ColorSwatch> swatches) {
    swatches_ = std::move(swatches);
    scroll_ = 0.f;
    invalidate_measure();
    invalidate_render();
}

void ColorPalette::scroll_by(float delta) {
    float mx = std::max(0.f, extent() - length());
    float s = std::clamp(scroll_ + delta, 0.f, mx);
    if (s != scroll_) { scroll_ = s; invalidate_render(); }
}

Rect ColorPalette::swatch_area() const {
    return orientation == Orientation::Vertical
        ? Rect{bounds().x, bounds().y, bounds().width, std::max(0.f, bounds().height - button_space())}
        : Rect{bounds().x, bounds().y, std::max(0.f, bounds().width - button_space()), bounds().height};
}

Rect ColorPalette::expand_button_rect() const {
    return orientation == Orientation::Vertical
        ? Rect{bounds().x + 2.f, bounds().bottom() - kExpandButtonSize, bounds().width - 4.f, kExpandButtonSize}
        : Rect{bounds().right() - kExpandButtonSize, bounds().y + 2.f, kExpandButtonSize, bounds().height - 4.f};
}

Rect ColorPalette::swatch_rect(int i) const {
    float off = static_cast<float>(i) * swatch_size - scroll_;
    return orientation == Orientation::Vertical
        ? Rect{bounds().x + 3.f, bounds().y + off, bounds().width - 6.f, swatch_size}
        : Rect{bounds().x + off, bounds().y + 3.f, swatch_size, bounds().height - 6.f};
}

int ColorPalette::index_at(Point p) const {
    if (!swatch_area().contains(p)) return -1;
    float along = (orientation == Orientation::Vertical) ? (p.y - bounds().y) : (p.x - bounds().x);
    int i = static_cast<int>(std::floor((along + scroll_) / swatch_size));
    return (i >= 0 && i < static_cast<int>(swatches_.size())) ? i : -1;
}

namespace {
/// A swatch's name with its RGB values and hex code (what a palette shows on hover by default).
std::string swatch_text(const ColorSwatch& s) {
    if (s.is_none()) return s.name.empty() ? std::string("No colour") : s.name;
    char buf[96];
    const unsigned r = (s.argb >> 16) & 0xFFu, g = (s.argb >> 8) & 0xFFu, b = s.argb & 0xFFu;
    std::snprintf(buf, sizeof buf, "R %u  G %u  B %u   #%02X%02X%02X", r, g, b, r, g, b);
    return s.name.empty() ? std::string(buf) : s.name + "\n" + buf;
}
} // namespace

std::optional<std::string> ColorPalette::tooltip_at(Point p) const {
    if (show_expand_button && expand_button_rect().contains(p)) return std::string(kExpandToolTip);
    int i = index_at(p);
    if (i < 0) return std::nullopt;
    if (describe_swatch) if (auto t = describe_swatch(i)) return t;
    return swatch_text(swatches_[static_cast<std::size_t>(i)]);
}

void ColorPalette::open_all_colors() {
    all_open_ = true;
    all_colors_opened.emit();
    invalidate_render();
}

void ColorPalette::close_all_colors() {
    all_open_ = false;
    invalidate_render();
}

Size ColorPalette::measure_core(Size available) {
    if (orientation == Orientation::Vertical) {
        return {is_nan(width()) ? swatch_size + 6.f : width(),
                is_nan(height()) ? std::min(is_finite(available.height) ? available.height : extent() + button_space(), extent() + button_space()) : height()};
    }
    return {is_nan(width()) ? std::min(is_finite(available.width) ? available.width : extent() + button_space(), extent() + button_space()) : width(),
            is_nan(height()) ? swatch_size + 6.f : height()};
}

void ColorPalette::render(DrawingContext& dc) {
    dc.fill_rect(bounds(), ProTheme::panel);
    dc.push_clip(swatch_area());
    for (int i = 0; i < static_cast<int>(swatches_.size()); ++i) {
        if (i == hover_) continue;
        Rect r = swatch_rect(i);
        if (r.bottom() < bounds().y || r.y > bounds().bottom() || r.right() < bounds().x || r.x > bounds().right()) continue;
        ColorDrawing::swatch(dc, r, swatches_[static_cast<std::size_t>(i)].argb, false, false, false, corner_radius, true);
    }
    if (hover_ >= 0 && hover_ < static_cast<int>(swatches_.size())) {
        ColorDrawing::swatch(dc, swatch_rect(hover_), swatches_[static_cast<std::size_t>(hover_)].argb, false, true, false, corner_radius, true);
    }
    dc.pop_clip();
    if (show_expand_button) {
        Rect o = expand_button_rect();
        if (hover_ == -2 || all_open_) dc.fill_rect(o, ProTheme::hover, 1.f, ProTheme::kRadius);
        dc.stroke_rect(o, ProTheme::border, 1.f, 2.f);
    }
}

std::vector<ColorSwatch> ColorPalette::default_palette() {
    return {
        {0x00000000u, "No color"},
        {0xFF000000u, "Black"}, {0xFF1A1A1Au, "90% Black"}, {0xFF333333u, "80% Black"},
        {0xFF4D4D4Du, "70% Black"}, {0xFF666666u, "60% Black"}, {0xFF808080u, "50% Black"},
        {0xFF999999u, "40% Black"}, {0xFFB3B3B3u, "30% Black"}, {0xFFCCCCCCu, "20% Black"},
        {0xFFE6E6E6u, "10% Black"}, {0xFFFFFFFFu, "White"},
        {0xFF00A0E9u, "Cyan"}, {0xFFE4007Fu, "Magenta"}, {0xFFFFF100u, "Yellow"},
        {0xFFE60012u, "Red"}, {0xFFFF6600u, "Orange"}, {0xFFFFC20Eu, "Gold"},
        {0xFF009944u, "Green"}, {0xFF8FC31Fu, "Grass Green"}, {0xFF00A99Du, "Turquoise"},
        {0xFF0068B7u, "Blue"}, {0xFF1D2088u, "Navy Blue"}, {0xFF920783u, "Purple"},
        {0xFFA0522Du, "Brown"}, {0xFFF5DEB3u, "Wheat"}, {0xFFFFC0CBu, "Pink"},
        {0xFF7FDBFFu, "Sky Blue"}, {0xFFB10DC9u, "Violet"}, {0xFF3D9970u, "Olive"}
    };
}

// ----------------------------------------------------------------------------- ColorMixer

ColorMixer::ColorMixer() {
    pointer_pressed.connect([this](PointerEventArgs& e) {
        if (e.button != PointerButton::Left) return;
        drag_ = hue_rect().contains(e.position) ? 2 : (square_rect().contains(e.position) ? 1 : 0);
        if (drag_ != 0) { pick(e.position); e.handled = true; }
    });
    pointer_moved.connect([this](PointerEventArgs& e) {
        if (drag_ != 0 && e.buttons != PointerButtons::None) pick(e.position);
    });
    pointer_released.connect([this](PointerEventArgs&) { drag_ = 0; });
}

void ColorMixer::set_color(Color c) {
    auto [h, s, v] = ColorMath::to_hsv(c);
    if (s > 0.0 && v > 0.0) h_ = h;
    s_ = s; v_ = v;
    invalidate_render();
}

void ColorMixer::pick(Point p) {
    if (drag_ == 2 || (drag_ == 0 && hue_rect().contains(p))) {
        Rect hr = hue_rect();
        h_ = std::clamp(static_cast<double>((p.y - hr.y) / std::max(1.f, hr.height)), 0.0, 1.0) * 360.0;
    } else {
        Rect r = square_rect();
        s_ = std::clamp(static_cast<double>((p.x - r.x) / std::max(1.f, r.width)), 0.0, 1.0);
        v_ = 1.0 - std::clamp(static_cast<double>((p.y - r.y) / std::max(1.f, r.height)), 0.0, 1.0);
    }
    invalidate_render();
    color_changed.emit(color());
}

Size ColorMixer::measure_core(Size) {
    return {is_nan(width()) ? 220.f : width(), is_nan(height()) ? 180.f : height()};
}

void ColorMixer::render(DrawingContext& dc) {
    Rect sq = square_rect();
    float cw = sq.width / kCells, ch = sq.height / kCells;
    dc.push_clip_path(ColorDrawing::round_rect_path(sq, 6.f), {}, FillRule::NonZero);
    for (int y = 0; y < kCells; ++y)
        for (int x = 0; x < kCells; ++x)
            dc.fill_rect({sq.x + x * cw, sq.y + y * ch, cw + 0.6f, ch + 0.6f},
                         ColorMath::from_hsv(h_, (x + 0.5) / kCells, 1.0 - (y + 0.5) / kCells));
    dc.pop_clip_path();
    dc.stroke_rect(sq, 0x26000000u, 1.f, 6.f);

    Rect hr = hue_rect();
    float hh = hr.height / 48.f;
    dc.push_clip_path(ColorDrawing::round_rect_path(hr, std::min(6.f, hr.width * 0.5f)), {}, FillRule::NonZero);
    for (int i = 0; i < 48; ++i)
        dc.fill_rect({hr.x, hr.y + i * hh, hr.width, hh + 0.6f}, ColorMath::from_hsv((i + 0.5) * 7.5, 1.0, 1.0));
    dc.pop_clip_path();
    dc.stroke_rect(hr, 0x26000000u, 1.f, std::min(6.f, hr.width * 0.5f));

    float px = sq.x + static_cast<float>(s_) * sq.width;
    float py = sq.y + static_cast<float>(1.0 - v_) * sq.height;
    dc.stroke_ellipse({px - 6.f, py - 6.f, 12.f, 12.f}, 0xFFFFFFFFu, 2.5f);
    dc.stroke_ellipse({px - 6.f, py - 6.f, 12.f, 12.f}, 0x99000000u, 1.f);

    float hy = hr.y + static_cast<float>(h_ / 360.0) * hr.height;
    Rect thumb{hr.x - 2.f, hy - 3.f, hr.width + 4.f, 6.f};
    dc.fill_rect(thumb, 0xFFFFFFFFu, 1.f, 3.f);
    dc.stroke_rect(thumb, 0x99000000u, 1.f, 3.f);
}

} // namespace iui::publishing
