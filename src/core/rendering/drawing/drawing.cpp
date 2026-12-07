// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/rendering/drawing/drawing.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <stdexcept>

namespace iui {

void PathData::num(float v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, " %.4g", static_cast<double>(v));
    data_ += buf;
}

void PathData::ensure_figure() {
    if (!open_) {
        Point p = current_.value_or(Point{0, 0});
        move_to(p.x, p.y);
    }
}

PathData& PathData::move_to(float x, float y) {
    data_ += data_.empty() ? "M" : " M";
    num(x); num(y);
    current_ = figure_start_ = Point{x, y};
    open_ = true;
    return *this;
}
PathData& PathData::line_to(float x, float y) {
    ensure_figure();
    data_ += " L"; num(x); num(y);
    current_ = Point{x, y};
    ++segment_count_;
    return *this;
}
PathData& PathData::cubic_to(float x1, float y1, float x2, float y2, float x, float y) {
    ensure_figure();
    data_ += " C"; num(x1); num(y1); num(x2); num(y2); num(x); num(y);
    current_ = Point{x, y};
    ++segment_count_;
    return *this;
}
PathData& PathData::quad_to(float x1, float y1, float x, float y) {
    ensure_figure();
    data_ += " Q"; num(x1); num(y1); num(x); num(y);
    current_ = Point{x, y};
    ++segment_count_;
    return *this;
}
PathData& PathData::arc_to(float rx, float ry, float rot, bool large, bool sweep, float x, float y) {
    ensure_figure();
    data_ += " A"; num(rx); num(ry); num(rot); data_ += large ? " 1" : " 0"; data_ += sweep ? " 1" : " 0"; num(x); num(y);
    current_ = Point{x, y};
    ++segment_count_;
    return *this;
}
PathData& PathData::close() {
    if (open_) {
        data_ += " Z";
        open_ = false;
        current_ = figure_start_;
    }
    return *this;
}
PathData& PathData::polygon(const std::vector<Point>& pts, bool closed) {
    for (std::size_t i = 0; i < pts.size(); ++i) {
        if (i == 0) move_to(pts[i].x, pts[i].y);
        else line_to(pts[i].x, pts[i].y);
    }
    return closed && !pts.empty() ? close() : *this;
}
PathData& PathData::rectangle(const Rect& r) {
    return move_to(r.x, r.y).line_to(r.right(), r.y).line_to(r.right(), r.bottom()).line_to(r.x, r.bottom()).close();
}
PathData& PathData::ellipse(float cx, float cy, float rx, float ry) {
    constexpr float k = 0.55228475f;
    float ox = rx * k, oy = ry * k;
    move_to(cx + rx, cy);
    cubic_to(cx + rx, cy + oy, cx + ox, cy + ry, cx, cy + ry);
    cubic_to(cx - ox, cy + ry, cx - rx, cy + oy, cx - rx, cy);
    cubic_to(cx - rx, cy - oy, cx - ox, cy - ry, cx, cy - ry);
    cubic_to(cx + ox, cy - ry, cx + rx, cy - oy, cx + rx, cy);
    return close();
}

std::vector<PathData::Segment> PathData::parse(std::string_view data) {
    std::vector<Segment> result;
    std::vector<std::string> tokens;
    std::size_t i = 0;
    while (i < data.size()) {
        while (i < data.size() && (data[i] == ' ' || data[i] == '\t' || data[i] == '\n' || data[i] == '\r')) ++i;
        if (i >= data.size()) break;
        std::size_t start = i;
        while (i < data.size() && data[i] != ' ' && data[i] != '\t' && data[i] != '\n' && data[i] != '\r') ++i;
        tokens.emplace_back(data.substr(start, i - start));
    }
    std::size_t t = 0;
    while (t < tokens.size()) {
        char op = tokens[t++][0];
        int n = 0;
        switch (op) {
            case 'M': case 'L': n = 2; break;
            case 'C': n = 6; break;
            case 'Q': n = 4; break;
            case 'A': n = 7; break;
            case 'Z': n = 0; break;
            default: throw std::runtime_error(std::string("Unknown path op '") + op + "'.");
        }
        if (t + static_cast<std::size_t>(n) > tokens.size()) throw std::runtime_error("Truncated path data.");
        Segment seg{op, {}};
        seg.args.reserve(static_cast<std::size_t>(n));
        for (int a = 0; a < n; ++a) seg.args.push_back(std::strtof(tokens[t++].c_str(), nullptr));
        result.push_back(std::move(seg));
    }
    return result;
}

Rect DrawingContext::map(const Rect& r) const {
    if (transform_.is_identity()) return r;
    Point p1 = transform_.transform({r.x, r.y});
    Point p2 = transform_.transform({r.right(), r.y});
    Point p3 = transform_.transform({r.right(), r.bottom()});
    Point p4 = transform_.transform({r.x, r.bottom()});
    float min_x = std::min({p1.x, p2.x, p3.x, p4.x});
    float min_y = std::min({p1.y, p2.y, p3.y, p4.y});
    float max_x = std::max({p1.x, p2.x, p3.x, p4.x});
    float max_y = std::max({p1.y, p2.y, p3.y, p4.y});
    return Rect::from_ltrb(min_x, min_y, max_x, max_y);
}

void DrawingContext::fill_rect(const Rect& r, Color c, float opacity, float radius) {
    if ((c >> 24) == 0) return;
    DrawCommand d; d.kind = DrawKind::FillRect; d.rect = map(r); d.color = c; d.opacity = opacity; d.radius = radius;
    list_.add(std::move(d));
}
void DrawingContext::stroke_rect(const Rect& r, Color c, float thickness, float radius) {
    if ((c >> 24) == 0) return;
    DrawCommand d; d.kind = DrawKind::StrokeRect; d.rect = map(r); d.color = c; d.thickness = thickness; d.radius = radius;
    list_.add(std::move(d));
}
void DrawingContext::line(Point a, Point b, Color c, float thickness) {
    if ((c >> 24) == 0) return;
    Point pa = transform_.transform(a), pb = transform_.transform(b);
    DrawCommand d; d.kind = DrawKind::Line; d.rect = {pa.x, pa.y, pb.x - pa.x, pb.y - pa.y}; d.color = c; d.thickness = thickness;
    list_.add(std::move(d));
}
void DrawingContext::fill_ellipse(const Rect& r, Color c) {
    if ((c >> 24) == 0) return;
    DrawCommand d; d.kind = DrawKind::Ellipse; d.rect = map(r); d.color = c; list_.add(std::move(d));
}
void DrawingContext::stroke_ellipse(const Rect& r, Color c, float thickness) {
    if ((c >> 24) == 0) return;
    DrawCommand d; d.kind = DrawKind::StrokeEllipse; d.rect = map(r); d.color = c; d.thickness = thickness; list_.add(std::move(d));
}
void DrawingContext::text(const Rect& r, std::string text, Color c, float font_size, float weight, const std::string& family, bool italic) {
    if (text.empty() || (c >> 24) == 0) return;
    DrawCommand d; d.kind = DrawKind::Text; d.rect = map(r); d.color = c; d.text = std::move(text);
    d.font_size = font_size; d.font_weight = weight; d.family = family.empty() ? "Segoe UI" : family; d.italic = italic;
    list_.add(std::move(d));
}
void DrawingContext::text(const Matrix& text_transform, const Rect& r, std::string text, Color c, float font_size,
                          float weight, const std::string& family, bool italic) {
    if (text.empty() || (c >> 24) == 0) return;
    DrawCommand push; push.kind = DrawKind::PushTransform; push.transform = text_transform.then(transform_);
    list_.add(std::move(push));
    DrawCommand d; d.kind = DrawKind::Text; d.rect = r; d.color = c; d.text = std::move(text);
    d.font_size = font_size; d.font_weight = weight; d.family = family.empty() ? "Segoe UI" : family; d.italic = italic;
    list_.add(std::move(d));
    DrawCommand pop; pop.kind = DrawKind::PopTransform;
    list_.add(std::move(pop));
}
void DrawingContext::text_in_box(const Rect& box, std::string txt, Color c, float font_size, float padding,
                                 bool center, float weight, const std::string& family) {
    if (txt.empty() || (c >> 24) == 0) return;
    float lh = std::max(1.f, font_size) * 1.25f;
    float y = box.y + std::max(0.f, std::round((box.height - lh) * 0.5f));
    float x = box.x + padding;
    if (center) {
        float est_w = static_cast<float>(txt.size()) * font_size * 0.55f;
        x = box.x + std::max(0.f, std::round((box.width - est_w) * 0.5f));
    }
    text({x, y, std::max(1.f, box.right() - x - (center ? 0.f : padding * 0.5f)), lh + 2.f},
         std::move(txt), c, font_size, weight, family.empty() ? "Segoe UI" : family);
}
void DrawingContext::fill_path(const std::string& data, Color c, const Matrix& pt, float opacity, FillRule rule) {
    if ((c >> 24) == 0 || data.empty()) return;
    DrawCommand d; d.kind = DrawKind::FillPath; d.path = data; d.color = c; d.opacity = opacity;
    d.fill_rule = rule; d.transform = pt.then(transform_);
    list_.add(std::move(d));
}
void DrawingContext::fill_path_gradient(const std::string& data, const std::string& gradient, Color fallback,
                                        const Matrix& pt, FillRule rule, float opacity) {
    if (data.empty()) return;
    if (gradient.empty()) { fill_path(data, fallback, pt, opacity, rule); return; }
    if (gradient[0] == 'C' || gradient[0] == 'Q') {
        fill_path_steps(data, gradient, fallback, pt, rule, opacity);
        return;
    }
    DrawCommand d; d.kind = DrawKind::FillPath; d.path = data; d.color = fallback; d.opacity = opacity;
    d.fill_rule = rule; d.gradient = "G" + gradient; d.transform = pt.then(transform_);
    list_.add(std::move(d));
}
void DrawingContext::fill_path_steps(const std::string& data, const std::string& spec, Color fallback,
                                     const Matrix& path_transform, FillRule rule, float opacity) {
    std::istringstream iss(spec);
    std::vector<std::string> t;
    std::string tok;
    while (iss >> tok) t.push_back(tok);
    if (t.size() < 12) { fill_path(data, fallback, path_transform, opacity, rule); return; }
    auto D = [&](std::size_t idx) { return std::strtod(t[idx].c_str(), nullptr); };
    double p0x = D(1), p0y = D(2), p1x = D(3), p1y = D(4);
    double ma = D(5), mb = D(6), mc = D(7), md = D(8), me = D(9), mf = D(10);
    int n = std::atoi(t[11].c_str());
    std::vector<std::pair<double, Color>> stops;
    for (int i = 0; i < n && static_cast<std::size_t>(13 + 2 * i) < t.size(); ++i) {
        double pos = std::strtod(t[static_cast<std::size_t>(12 + 2 * i)].c_str(), nullptr);
        Color col = static_cast<Color>(std::strtoul(t[static_cast<std::size_t>(13 + 2 * i)].c_str(), nullptr, 16));
        stops.emplace_back(pos, col);
    }
    if (stops.size() < 2) { fill_path(data, fallback, path_transform, opacity, rule); return; }
    std::sort(stops.begin(), stops.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    auto at = [&](double x) -> Color {
        if (x <= stops.front().first) return stops.front().second;
        if (x >= stops.back().first) return stops.back().second;
        for (std::size_t i = 1; i < stops.size(); ++i) {
            if (x <= stops[i].first) {
                auto [a, ca] = stops[i - 1];
                auto [b, cb] = stops[i];
                double f = (b - a <= 1e-12) ? 0.0 : (x - a) / (b - a);
                auto ch = [&](int sh) -> std::uint32_t {
                    double va = static_cast<double>((ca >> sh) & 255u);
                    double vb = static_cast<double>((cb >> sh) & 255u);
                    return static_cast<std::uint32_t>(std::lround(va + (vb - va) * f)) & 255u;
                };
                return (ch(24) << 24) | (ch(16) << 16) | (ch(8) << 8) | ch(0);
            }
        }
        return stops.back().second;
    };
    double det = ma * md - mb * mc;
    if (std::fabs(det) < 1e-12) { fill_path(data, fallback, path_transform, opacity, rule); return; }
    auto to_world = [&](double x, double y) -> std::pair<double, double> { return {ma * x + mc * y + me, mb * x + md * y + mf}; };
    auto to_local = [&](double x, double y) -> std::pair<double, double> {
        x -= me; y -= mf;
        return {(md * x - mc * y) / det, (-mb * x + ma * y) / det};
    };
    double reach = 1e-3;
    try {
        auto segs = PathData::parse(data);
        for (const auto& s : segs) {
            for (std::size_t k = 0; k + 1 < s.args.size(); k += 2) {
                auto [lx, ly] = to_local(s.args[k], s.args[k + 1]);
                reach = std::max(reach, std::max(std::fabs(lx - p0x), std::fabs(ly - p0y)) * 1.5);
            }
        }
    } catch (...) {}
    auto poly = [&](std::initializer_list<std::pair<double, double>> pts) {
        PathData pd;
        bool first = true;
        for (auto [px, py] : pts) {
            auto [wx, wy] = to_world(px, py);
            if (first) { pd.move_to(static_cast<float>(wx), static_cast<float>(wy)); first = false; }
            else pd.line_to(static_cast<float>(wx), static_cast<float>(wy));
        }
        return pd.close().str();
    };
    push_clip_path(data, path_transform, rule);
    if (opacity < 1.f) push_opacity(opacity);
    double dx = p1x - p0x, dy = p1y - p0y;
    if (spec[0] == 'C') {
        constexpr int steps = 180;
        constexpr double kPi = 3.14159265358979323846;
        double a0 = std::atan2(dy, dx), r = reach * 2.0;
        for (int i = 0; i < steps; ++i) {
            double s0 = a0 + 2.0 * kPi * i / steps;
            double s1 = a0 + 2.0 * kPi * (i + 1.35) / steps;
            fill_path(poly({{p0x, p0y}, {p0x + r * std::cos(s0), p0y + r * std::sin(s0)}, {p0x + r * std::cos(s1), p0y + r * std::sin(s1)}}),
                      at((i + 0.5) / steps), path_transform, 1.f, FillRule::NonZero);
        }
    } else {
        double len = std::sqrt(dx * dx + dy * dy);
        if (len < 1e-9) len = 1.0;
        double ux = dx / len, uy = dy / len, vx = -uy, vy = ux;
        auto corner = [&](double h, int sx, int sy) -> std::pair<double, double> {
            return {p0x + (ux * sx + vx * sy) * h, p0y + (uy * sx + vy * sy) * h};
        };
        auto sq = [&](double h) { return poly({corner(h, -1, -1), corner(h, 1, -1), corner(h, 1, 1), corner(h, -1, 1)}); };
        fill_path(sq(std::max(reach * 2.0, len)), at(1.0), path_transform, 1.f, FillRule::NonZero);
        constexpr int steps = 96;
        for (int i = steps - 1; i >= 0; --i) {
            fill_path(sq(len * (i + 1) / steps), at((i + 0.5) / steps), path_transform, 1.f, FillRule::NonZero);
        }
    }
    if (opacity < 1.f) pop_opacity();
    pop_clip_path();
}
void DrawingContext::stroke_path(const std::string& data, Color c, const Matrix& pt, float thickness,
                                 bool dashed, bool screen_width, float opacity, int cap, int join,
                                 const std::string& dash_pattern) {
    if ((c >> 24) == 0 || data.empty()) return;
    float scale = std::sqrt(std::fabs(pt.determinant()));
    float width = (screen_width && scale > 0.f) ? (thickness / scale) : thickness;
    float pen = (cap < 0 && join < 0)
        ? 14.f
        : static_cast<float>(100 + std::clamp(cap < 0 ? 1 : cap, 0, 2) * 3 + std::clamp(join < 0 ? 1 : join, 0, 2));
    DrawCommand d; d.kind = DrawKind::StrokePath; d.path = data; d.color = c; d.thickness = width;
    d.font_size = pen; d.opacity = opacity; d.dashed = dashed || !dash_pattern.empty();
    if (!dash_pattern.empty()) d.family = "D " + dash_pattern;
    d.transform = pt.then(transform_);
    list_.add(std::move(d));
}
void DrawingContext::image(const std::string& path, const Rect& dest, const Matrix& transform, float opacity, StretchMode stretch) {
    if (path.empty() || opacity <= 0.f) return;
    DrawCommand d; d.kind = DrawKind::Image; d.rect = dest; d.color = 0xFFFFFFFFu; d.text = path;
    d.opacity = std::clamp(opacity, 0.f, 1.f); d.stretch = stretch; d.transform = transform.then(transform_);
    list_.add(std::move(d));
}
void DrawingContext::draw_rgba_surface(const Rect& bounds, std::uint32_t id, float opacity, bool nearest_neighbor) {
    DrawCommand d; d.kind = DrawKind::RgbaSurface; d.rect = map(bounds); d.surface_id = id;
    d.opacity = opacity; d.stretch = nearest_neighbor ? StretchMode::None : StretchMode::Fill;
    list_.add(std::move(d));
}
void DrawingContext::push_clip(const Rect& r) {
    DrawCommand d; d.kind = DrawKind::PushClip; d.rect = map(r); list_.add(std::move(d)); ++clip_depth_;
}
void DrawingContext::pop_clip() {
    if (clip_depth_ == 0) return;
    DrawCommand d; d.kind = DrawKind::PopClip; list_.add(std::move(d)); --clip_depth_;
}
void DrawingContext::push_clip_path(const std::string& data, const Matrix& transform, FillRule rule) {
    DrawCommand d; d.kind = DrawKind::PushLayer; d.path = data; d.fill_rule = rule;
    d.opacity = 1.f; d.transform = transform.then(transform_);
    list_.add(std::move(d));
}
void DrawingContext::pop_clip_path() {
    DrawCommand d; d.kind = DrawKind::PopLayer; list_.add(std::move(d));
}
void DrawingContext::push_opacity(float opacity) {
    DrawCommand d; d.kind = DrawKind::PushLayer; d.opacity = std::clamp(opacity, 0.f, 1.f);
    list_.add(std::move(d));
}
void DrawingContext::push_opacity_mask(const std::string& gradient, const Rect& content_bounds,
                                       const Matrix& transform, float opacity) {
    DrawCommand d; d.kind = DrawKind::PushLayer;
    d.rect = content_bounds;
    d.opacity = std::clamp(opacity, 0.f, 1.f);
    d.transform = transform.then(transform_);
    if (!gradient.empty()) d.gradient = (gradient[0] == 'G') ? gradient : ("G" + gradient);
    list_.add(std::move(d));
}
void DrawingContext::pop_opacity() {
    DrawCommand d; d.kind = DrawKind::PopLayer; list_.add(std::move(d));
}
void DrawingContext::push_transform(const Matrix& m) { stack_.push_back(transform_); transform_ = m.then(transform_); }
void DrawingContext::pop_transform() { if (!stack_.empty()) { transform_ = stack_.back(); stack_.pop_back(); } }
void DrawingContext::finish() {
    while (clip_depth_ > 0) pop_clip();
    while (!stack_.empty()) pop_transform();
}

} // namespace iui
