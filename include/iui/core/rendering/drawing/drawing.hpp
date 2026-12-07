// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "iui/core/base/geometry.hpp"
#include "iui/core/rendering/display_list/display_list.hpp"

namespace iui {

class DrawingContext;

/// Implemented by visuals or helper objects that draw themselves into a DrawingContext.
class IRenderable {
public:
    virtual ~IRenderable() = default;
    virtual void render(DrawingContext& dc) = 0;
};

/// Shared UI metrics: rounded corners, hairline borders and the fine UI font.
struct UiMetrics {
    static constexpr float kCornerRadius = 3.f;
    static constexpr float kFontSize = 12.f;
    static constexpr float kTextPadding = 6.f;
    static constexpr Color kBoxBorder = 0xFFC9CFD6u;
};

/// Builds M/L/C/Q/A/Z path data.
class PathData {
public:
    struct Segment {
        char op = 0;
        std::vector<float> args;
    };

    PathData& move_to(float x, float y);
    PathData& line_to(float x, float y);
    PathData& cubic_to(float x1, float y1, float x2, float y2, float x, float y);
    PathData& quad_to(float x1, float y1, float x, float y);
    PathData& arc_to(float rx, float ry, float rotation_deg, bool large_arc, bool sweep_clockwise, float x, float y);
    PathData& close();
    PathData& polygon(const std::vector<Point>& pts, bool closed = true);
    PathData& rectangle(const Rect& r);
    PathData& ellipse(float cx, float cy, float rx, float ry);

    const std::string& str() const { return data_; }
    bool empty() const { return data_.empty(); }
    int segment_count() const { return segment_count_; }
    std::optional<Point> current() const { return current_; }
    std::optional<Point> figure_start() const { return figure_start_; }

    /// Parses compact path data ("M x y L x y ... Z") back into segments.
    static std::vector<Segment> parse(std::string_view data);

private:
    void num(float v);
    void ensure_figure();
    std::string data_;
    bool open_ = false;
    int segment_count_ = 0;
    std::optional<Point> current_;
    std::optional<Point> figure_start_;
};

/// Records draw commands into a DisplayList through a transform stack.
class DrawingContext {
public:
    explicit DrawingContext(DisplayList& list, Matrix transform = {}) : list_(list), transform_(transform) {}
    DisplayList& list() { return list_; }
    const Matrix& transform() const { return transform_; }
    Rect map(const Rect& r) const;

    void fill_rect(const Rect& r, Color c, float opacity = 1, float radius = 0);
    void stroke_rect(const Rect& r, Color c, float thickness = 1, float radius = 0);
    void box(const Rect& r, Color fill, Color border, float radius = UiMetrics::kCornerRadius) {
        fill_rect(r, fill, 1.f, radius);
        stroke_rect(r, border, 1.f, radius);
    }
    void line(Point a, Point b, Color c, float thickness = 1);
    void fill_ellipse(const Rect& r, Color c);
    void stroke_ellipse(const Rect& r, Color c, float thickness = 1);
    void text(const Rect& r, std::string text, Color c, float font_size = 12, float weight = 400,
              const std::string& family = "Segoe UI", bool italic = false);
    void text(const Matrix& text_transform, const Rect& r, std::string text, Color c, float font_size = 12,
              float weight = 400, const std::string& family = "Segoe UI", bool italic = false);
    void text_in_box(const Rect& box, std::string text, Color c, float font_size = UiMetrics::kFontSize,
                     float padding = UiMetrics::kTextPadding, bool center = false, float weight = 400,
                     const std::string& family = "Segoe UI");
    void fill_path(const std::string& data, Color c, const Matrix& path_transform = {}, float opacity = 1,
                   FillRule rule = FillRule::NonZero);
    void fill_path_gradient(const std::string& data, const std::string& gradient, Color fallback,
                            const Matrix& path_transform = {}, FillRule rule = FillRule::EvenOdd, float opacity = 1);
    void stroke_path(const std::string& data, Color c, const Matrix& path_transform = {}, float thickness = 1,
                     bool dashed = false, bool screen_width = false, float opacity = 1,
                     int cap = -1, int join = -1, const std::string& dash_pattern = {});
    void image(const std::string& path, const Rect& dest, const Matrix& transform = {}, float opacity = 1,
               StretchMode stretch = StretchMode::Fill);
    /// Draws a GPU RGBA surface previously uploaded to the render backend (raster canvases, video frames).
    void draw_rgba_surface(const Rect& bounds, std::uint32_t surface_id, float opacity = 1, bool nearest_neighbor = false);
    void push_clip(const Rect& r);
    void pop_clip();
    void push_clip_path(const std::string& data, const Matrix& transform = {}, FillRule rule = FillRule::EvenOdd);
    void pop_clip_path();
    void push_opacity(float opacity);
    void push_opacity_mask(const std::string& gradient, const Rect& content_bounds = {},
                           const Matrix& transform = {}, float opacity = 1.f);
    void pop_opacity();
    void push_transform(const Matrix& m);
    void pop_transform();
    void finish();

private:
    void fill_path_steps(const std::string& data, const std::string& spec, Color fallback,
                         const Matrix& path_transform, FillRule rule, float opacity);

    DisplayList& list_;
    Matrix transform_;
    std::vector<Matrix> stack_;
    int clip_depth_ = 0;
};

} // namespace iui
