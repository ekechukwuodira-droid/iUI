// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace iui {

constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();
inline bool is_nan(float v) { return std::isnan(v); }
inline bool is_finite(float v) { return std::isfinite(v); }

/// 0xAARRGGBB, straight alpha.
using Color = std::uint32_t;
constexpr Color argb(unsigned a, unsigned r, unsigned g, unsigned b) { return (a << 24) | (r << 16) | (g << 8) | b; }
constexpr Color rgb(std::uint32_t rgb24, float alpha = 1.f) {
    return (static_cast<std::uint32_t>(alpha * 255.f + 0.5f) << 24) | (rgb24 & 0xFFFFFFu);
}
constexpr Color with_alpha(Color c, float alpha) {
    return (static_cast<std::uint32_t>(alpha * 255.f + 0.5f) << 24) | (c & 0xFFFFFFu);
}
constexpr std::uint8_t color_a(Color c) { return static_cast<std::uint8_t>((c >> 24) & 0xFFu); }
constexpr std::uint8_t color_r(Color c) { return static_cast<std::uint8_t>((c >> 16) & 0xFFu); }
constexpr std::uint8_t color_g(Color c) { return static_cast<std::uint8_t>((c >> 8) & 0xFFu); }
constexpr std::uint8_t color_b(Color c) { return static_cast<std::uint8_t>(c & 0xFFu); }

enum class Orientation { Horizontal, Vertical };
enum class PlacementMode { Bottom, Top, Left, Right, Center, Custom };
enum class Visibility { Visible, Hidden, Collapsed };
enum class FontWeight { Thin = 100, Light = 300, Normal = 400, Medium = 500, SemiBold = 600, Bold = 700, ExtraBold = 800, Black = 900 };
enum class FontStyle { Normal, Italic, Oblique };
enum class TextAlignment { Left, Center, Right, Justify };
enum class HorizontalAlignment { Left, Center, Right, Stretch };
enum class VerticalAlignment { Top, Center, Bottom, Stretch };
enum class StretchMode { None = 0, Fill = 1, Uniform = 2, UniformToFill = 3 };

struct Point { float x = 0, y = 0; };
inline bool operator==(Point a, Point b) { return a.x == b.x && a.y == b.y; }
inline bool operator!=(Point a, Point b) { return !(a == b); }
inline Point operator+(Point a, Point b) { return {a.x + b.x, a.y + b.y}; }
inline Point operator-(Point a, Point b) { return {a.x - b.x, a.y - b.y}; }

struct Size { float width = 0, height = 0; };
inline bool operator==(Size a, Size b) { return a.width == b.width && a.height == b.height; }

struct Rect {
    float x = 0, y = 0, width = 0, height = 0;
    float right() const { return x + width; }
    float bottom() const { return y + height; }
    float center_x() const { return x + width * 0.5f; }
    float center_y() const { return y + height * 0.5f; }
    bool is_empty() const { return width <= 0 || height <= 0; }
    bool contains(Point p) const { return p.x >= x && p.x < right() && p.y >= y && p.y < bottom(); }
    Rect inflate(float dx, float dy) const { return {x - dx, y - dy, width + 2 * dx, height + 2 * dy}; }
    Rect intersect(const Rect& o) const {
        float l = std::max(x, o.x), t = std::max(y, o.y), r = std::min(right(), o.right()), b = std::min(bottom(), o.bottom());
        return r > l && b > t ? Rect{l, t, r - l, b - t} : Rect{};
    }
    static Rect from_ltrb(float l, float t, float r, float b) { return {l, t, r - l, b - t}; }
};
inline bool operator==(const Rect& a, const Rect& b) { return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height; }

struct Thickness {
    float left = 0, top = 0, right = 0, bottom = 0;
    Thickness() = default;
    explicit Thickness(float u) : left(u), top(u), right(u), bottom(u) {}
    Thickness(float l, float t, float r, float b) : left(l), top(t), right(r), bottom(b) {}
    float horizontal() const { return left + right; }
    float vertical() const { return top + bottom; }
};

/// 2D affine matrix (row-vector convention, like System.Windows.Media.Matrix).
struct Matrix {
    float m11 = 1, m12 = 0, m21 = 0, m22 = 1, dx = 0, dy = 0;
    static Matrix identity() { return {}; }
    static Matrix translation(float tx, float ty) { Matrix m; m.dx = tx; m.dy = ty; return m; }
    static Matrix scaling(float sx, float sy) { Matrix m; m.m11 = sx; m.m22 = sy; return m; }
    static Matrix rotation(float radians) {
        float c = std::cos(radians), s = std::sin(radians);
        return {c, s, -s, c, 0, 0};
    }
    Point transform(Point p) const { return {p.x * m11 + p.y * m21 + dx, p.x * m12 + p.y * m22 + dy}; }
    bool is_identity() const { return m11 == 1 && m12 == 0 && m21 == 0 && m22 == 1 && dx == 0 && dy == 0; }
    float determinant() const { return m11 * m22 - m12 * m21; }
    bool try_invert(Matrix& out) const {
        float det = determinant();
        if (std::fabs(det) < 1e-12f) return false;
        float inv = 1.f / det;
        out = {m22 * inv, -m12 * inv, -m21 * inv, m11 * inv,
               (m21 * dy - m22 * dx) * inv, (m12 * dx - m11 * dy) * inv};
        return true;
    }
    /// this applied first, then o.
    Matrix then(const Matrix& o) const {
        return {m11 * o.m11 + m12 * o.m21, m11 * o.m12 + m12 * o.m22,
                m21 * o.m11 + m22 * o.m21, m21 * o.m12 + m22 * o.m22,
                dx * o.m11 + dy * o.m21 + o.dx, dx * o.m12 + dy * o.m22 + o.dy};
    }
};

} // namespace iui
