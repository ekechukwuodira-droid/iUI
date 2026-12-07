// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/rendering/icons/icons.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <sstream>

namespace iui {

namespace {

constexpr int kSub = 4;
constexpr float kPi = 3.14159265358979323846f;

std::vector<PathData::Segment> parse_lenient(std::string_view data) {
    std::string cleaned(data);
    for (char& c : cleaned) if (c == ',') c = ' ';
    std::istringstream iss(cleaned);
    std::vector<std::string> tokens;
    std::string tok;
    while (iss >> tok) tokens.push_back(tok);

    std::vector<PathData::Segment> out;
    std::size_t i = 0;
    while (i < tokens.size()) {
        char op = tokens[i++][0];
        int n = -1;
        switch (op) {
            case 'M': case 'L': n = 2; break;
            case 'C': n = 6; break;
            case 'Q': n = 4; break;
            case 'A': n = 7; break;
            case 'Z': n = 0; break;
            default: break;
        }
        if (n < 0) break;
        PathData::Segment seg{op, {}};
        seg.args.resize(static_cast<std::size_t>(n), 0.f);
        for (int k = 0; k < n && i < tokens.size(); ++k)
            seg.args[static_cast<std::size_t>(k)] = std::strtof(tokens[i++].c_str(), nullptr);
        out.push_back(std::move(seg));
    }
    return out;
}

std::vector<Point> sample_arc(Point p0, float rx, float ry, float rot_deg, bool large, bool sweep, Point p1) {
    std::vector<Point> out;
    rx = std::fabs(rx); ry = std::fabs(ry);
    if (rx < 1e-6f || ry < 1e-6f || (p0.x == p1.x && p0.y == p1.y)) { out.push_back(p1); return out; }
    float phi = rot_deg * kPi / 180.f, cs = std::cos(phi), sn = std::sin(phi);
    float dx = (p0.x - p1.x) * 0.5f, dy = (p0.y - p1.y) * 0.5f;
    float x1 = cs * dx + sn * dy, y1 = -sn * dx + cs * dy;
    float lam = x1 * x1 / (rx * rx) + y1 * y1 / (ry * ry);
    if (lam > 1.f) { float s = std::sqrt(lam); rx *= s; ry *= s; }
    float num = rx * rx * ry * ry - rx * rx * y1 * y1 - ry * ry * x1 * x1;
    float den = rx * rx * y1 * y1 + ry * ry * x1 * x1;
    float coef = den > 0.f ? std::sqrt(std::max(0.f, num / den)) : 0.f;
    if (large == sweep) coef = -coef;
    float cxp = coef * rx * y1 / ry, cyp = -coef * ry * x1 / rx;
    float cx = cs * cxp - sn * cyp + (p0.x + p1.x) * 0.5f;
    float cy = sn * cxp + cs * cyp + (p0.y + p1.y) * 0.5f;
    auto angle = [](float ux, float uy, float vx, float vy) { return std::atan2(ux * vy - uy * vx, ux * vx + uy * vy); };
    float t1 = angle(1.f, 0.f, (x1 - cxp) / rx, (y1 - cyp) / ry);
    float dt = angle((x1 - cxp) / rx, (y1 - cyp) / ry, (-x1 - cxp) / rx, (-y1 - cyp) / ry);
    if (!sweep && dt > 0.f) dt -= 2.f * kPi;
    else if (sweep && dt < 0.f) dt += 2.f * kPi;
    int steps = std::max(4, static_cast<int>(std::ceil(std::fabs(dt) / (kPi / 12.f))));
    for (int i = 1; i <= steps; ++i) {
        float t = t1 + dt * static_cast<float>(i) / static_cast<float>(steps);
        float ex = rx * std::cos(t), ey = ry * std::sin(t);
        out.push_back({cs * ex - sn * ey + cx, sn * ex + cs * ey + cy});
    }
    return out;
}

std::vector<std::vector<Point>> flatten(std::string_view data, const Matrix& m) {
    std::vector<std::vector<Point>> polys;
    std::vector<Point>* cur = nullptr;
    Point pen{}, start{};
    auto ensure = [&]() -> std::vector<Point>& {
        if (!cur) { polys.push_back({m.transform(pen)}); cur = &polys.back(); }
        return *cur;
    };
    for (const auto& [op, a] : parse_lenient(data)) {
        switch (op) {
            case 'M':
                polys.emplace_back();
                cur = &polys.back();
                pen = start = {a[0], a[1]};
                cur->push_back(m.transform(pen));
                break;
            case 'L':
                ensure();
                pen = {a[0], a[1]};
                cur->push_back(m.transform(pen));
                break;
            case 'C': {
                ensure();
                Point p1{a[0], a[1]}, p2{a[2], a[3]}, p3{a[4], a[5]};
                for (int i = 1; i <= 12; ++i) {
                    float t = static_cast<float>(i) / 12.f, u = 1.f - t;
                    float x = u*u*u*pen.x + 3*u*u*t*p1.x + 3*u*t*t*p2.x + t*t*t*p3.x;
                    float y = u*u*u*pen.y + 3*u*u*t*p1.y + 3*u*t*t*p2.y + t*t*t*p3.y;
                    cur->push_back(m.transform({x, y}));
                }
                pen = p3;
                break;
            }
            case 'Q': {
                ensure();
                Point p1{a[0], a[1]}, p2{a[2], a[3]};
                for (int i = 1; i <= 10; ++i) {
                    float t = static_cast<float>(i) / 10.f, u = 1.f - t;
                    cur->push_back(m.transform({u*u*pen.x + 2*u*t*p1.x + t*t*p2.x,
                                                u*u*pen.y + 2*u*t*p1.y + t*t*p2.y}));
                }
                pen = p2;
                break;
            }
            case 'A': {
                ensure();
                for (Point pt : sample_arc(pen, a[0], a[1], a[2], a[3] != 0.f, a[4] != 0.f, {a[5], a[6]}))
                    cur->push_back(m.transform(pt));
                pen = {a[5], a[6]};
                break;
            }
            case 'Z':
                if (cur && !cur->empty()) cur->push_back(cur->front());
                pen = start;
                cur = nullptr;
                break;
        }
    }
    return polys;
}

void scan_fill(const std::vector<std::vector<Point>>& polys, bool even_odd, int width, int height, std::vector<std::uint8_t>& bits) {
    int sw = width * kSub, sh = height * kSub;
    std::vector<std::pair<float, int>> xs;
    for (int sy = 0; sy < sh; ++sy) {
        float yc = (static_cast<float>(sy) + 0.5f) / static_cast<float>(kSub);
        xs.clear();
        for (const auto& poly : polys) {
            std::size_t n = poly.size();
            if (n < 3) continue;
            for (std::size_t i = 0; i < n; ++i) {
                Point a = poly[i], b = poly[(i + 1) % n];
                if (a.y == b.y) continue;
                bool up = a.y < b.y;
                float y0 = up ? a.y : b.y, y1 = up ? b.y : a.y;
                if (yc < y0 || yc >= y1) continue;
                float t = (yc - a.y) / (b.y - a.y);
                xs.emplace_back(a.x + t * (b.x - a.x), up ? 1 : -1);
            }
        }
        if (xs.size() < 2) continue;
        std::sort(xs.begin(), xs.end(), [](const auto& p, const auto& q) { return p.first < q.first; });
        int winding = 0;
        for (std::size_t i = 0; i + 1 < xs.size(); ++i) {
            winding += xs[i].second;
            bool inside = even_odd ? (((i + 1) % 2) == 1) : (winding != 0);
            if (!inside) continue;
            int from = std::max(0, static_cast<int>(std::ceil(xs[i].first * kSub - 0.5f)));
            int to = std::min(sw - 1, static_cast<int>(std::floor(xs[i + 1].first * kSub - 0.5f)));
            for (int sx = from; sx <= to; ++sx)
                bits[static_cast<std::size_t>(sy * sw + sx)] = 1;
        }
    }
}

void accumulate(const std::vector<std::uint8_t>& bits, int width, int height, std::vector<std::uint8_t>& mask) {
    int sw = width * kSub;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            int n = 0;
            for (int sy = 0; sy < kSub; ++sy) {
                int row = (y * kSub + sy) * sw + x * kSub;
                for (int sx = 0; sx < kSub; ++sx) n += bits[static_cast<std::size_t>(row + sx)];
            }
            mask[static_cast<std::size_t>(y * width + x)] = static_cast<std::uint8_t>(std::min(255, n * 255 / (kSub * kSub)));
        }
    }
}

std::vector<std::uint8_t> fill_mask(std::string_view data, const Matrix& m, bool even_odd, int width, int height) {
    std::vector<std::uint8_t> mask(static_cast<std::size_t>(width * height), 0);
    std::vector<std::uint8_t> bits(static_cast<std::size_t>(width * kSub * height * kSub), 0);
    scan_fill(flatten(data, m), even_odd, width, height, bits);
    accumulate(bits, width, height, mask);
    return mask;
}

std::vector<std::uint8_t> stroke_mask(std::string_view data, const Matrix& m, float w, int width, int height) {
    std::vector<std::uint8_t> mask(static_cast<std::size_t>(width * height), 0);
    std::vector<std::uint8_t> bits(static_cast<std::size_t>(width * kSub * height * kSub), 0);
    float r = std::max(0.5f, w * 0.5f);
    for (const auto& poly : flatten(data, m)) {
        for (std::size_t i = 0; i + 1 < poly.size(); ++i) {
            Point a = poly[i], b = poly[i + 1];
            float dx = b.x - a.x, dy = b.y - a.y, len = std::sqrt(dx * dx + dy * dy);
            if (len < 1e-4f) continue;
            float nx = -dy / len * r, ny = dx / len * r;
            std::vector<std::vector<Point>> q = {{{a.x + nx, a.y + ny}, {b.x + nx, b.y + ny},
                                                  {b.x - nx, b.y - ny}, {a.x - nx, a.y - ny}}};
            scan_fill(q, false, width, height, bits);
        }
        for (Point c : poly) {
            std::vector<Point> disc;
            disc.reserve(12);
            for (int i = 0; i < 12; ++i) {
                float t = static_cast<float>(i) * kPi / 6.f;
                disc.push_back({c.x + r * std::cos(t), c.y + r * std::sin(t)});
            }
            scan_fill({disc}, false, width, height, bits);
        }
    }
    accumulate(bits, width, height, mask);
    return mask;
}

void composite(std::vector<std::uint32_t>& image, int width, int height, const std::vector<std::uint8_t>& mask, Color color) {
    std::uint32_t ca = color >> 24;
    if (ca == 0) return;
    for (int i = 0; i < width * height; ++i) {
        std::uint32_t mv = mask[static_cast<std::size_t>(i)];
        if (mv == 0) continue;
        std::uint32_t a = ca * mv / 255u;
        image[static_cast<std::size_t>(i)] = IconRasterizer::over((a << 24) | (color & 0x00FFFFFFu), image[static_cast<std::size_t>(i)]);
    }
}

} // namespace

std::uint32_t IconRasterizer::over(std::uint32_t src, std::uint32_t dst) {
    float sa = static_cast<float>(src >> 24) / 255.f;
    float da = static_cast<float>(dst >> 24) / 255.f;
    float oa = sa + da * (1.f - sa);
    if (oa <= 0.f) return 0;
    auto ch = [&](int sh) -> std::uint32_t {
        float sc = static_cast<float>((src >> sh) & 255u);
        float dc = static_cast<float>((dst >> sh) & 255u);
        return static_cast<std::uint32_t>(std::clamp(std::lround((sc * sa + dc * da * (1.f - sa)) / oa), 0L, 255L));
    };
    auto a = static_cast<std::uint32_t>(std::clamp(std::lround(oa * 255.f), 0L, 255L));
    return (a << 24) | (ch(16) << 16) | (ch(8) << 8) | ch(0);
}

std::vector<std::uint32_t> IconRasterizer::render(std::string_view name, int size, Color color, Color accent, float stroke_width) {
    const IconDefinition* icon = Icons::get(name);
    if (!icon || size <= 0) return {};
    std::vector<std::uint32_t> image(static_cast<std::size_t>(size * size), 0);
    draw(image, size, size, *icon, 0.f, 0.f, static_cast<float>(size), color, accent, stroke_width);
    return image;
}

void IconRasterizer::draw(std::vector<std::uint32_t>& image, int width, int height, const IconDefinition& icon,
                          float x, float y, float size, Color color, Color accent, float stroke_width) {
    if (width <= 0 || height <= 0 || size <= 0.f) return;
    float scale = size / 24.f;
    Matrix m = Matrix::scaling(scale, scale).then(Matrix::translation(x, y));
    if (icon.is_layered()) {
        float k = std::clamp(scale, 0.75f, 1.5f);
        for (const auto& l : icon.layers) {
            auto mask = l.stroke ? stroke_mask(l.data, m, l.width * k, width, height)
                                 : fill_mask(l.data, m, l.even_odd, width, height);
            composite(image, width, height, mask, l.color);
        }
        return;
    }
    if (!icon.fill.empty()) composite(image, width, height, fill_mask(icon.fill, m, false, width, height), color);
    if (!icon.stroke.empty()) composite(image, width, height, stroke_mask(icon.stroke, m, stroke_width, width, height), color);
    if (!icon.accent.empty()) composite(image, width, height, fill_mask(icon.accent, m, false, width, height), accent);
}

void IconRasterizer::halo(std::vector<std::uint32_t>& image, int width, int height, int radius, Color halo_color) {
    auto src = image;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            std::uint32_t best = 0;
            for (int dy = -radius; dy <= radius; ++dy) {
                for (int dx = -radius; dx <= radius; ++dx) {
                    int xx = x + dx, yy = y + dy;
                    if (xx < 0 || yy < 0 || xx >= width || yy >= height || dx * dx + dy * dy > radius * radius + 1) continue;
                    best = std::max(best, src[static_cast<std::size_t>(yy * width + xx)] >> 24);
                }
            }
            if (best == 0) continue;
            std::uint32_t under = (best << 24) | (halo_color & 0x00FFFFFFu);
            image[static_cast<std::size_t>(y * width + x)] = over(src[static_cast<std::size_t>(y * width + x)], under);
        }
    }
}

} // namespace iui
