// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// Wave 7: FillPath / StrokePath / StrokeEllipse native draw commands. Path geometries are cached by their
// text (they are device-independent factory resources, so they survive device loss); the managed side
// draws paths in document coordinates under a transform, so panning and zooming reuse the same geometry.
#include "SceneGraph.h"
#include "PathParse.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>
namespace iui {

static D2D1_COLOR_F PathColor(UINT32 argb, float opacity) {
    float a = ((argb >> 24) & 0xFF) / 255.f * std::clamp(opacity, 0.f, 1.f);
    return D2D1::ColorF(((argb >> 16) & 0xFF) / 255.f, ((argb >> 8) & 0xFF) / 255.f, (argb & 0xFF) / 255.f, a);
}

// A fountain fill from its text form: "G" then "L|R x0 y0 x1 y1 a b c d e f n pos AARRGGBB ...". The points are in
// the shape's own space and a..f map that space onto the path's, which becomes the brush transform.
HRESULT SceneGraph::CreateGradientBrush(const char* spec, float opacity, ID2D1Brush** out) {
    auto* d2d = m_d3d.D2DContext();
    if (!d2d || !out) return E_INVALIDARG;
    *out = nullptr;
    if (!spec || spec[0] != 'G') return E_INVALIDARG;
    const char* p = spec + 1;
    while (*p == ' ') ++p;
    char type = *p++;
    if (type != 'L' && type != 'R') return E_INVALIDARG;
    double v[10];
    char* end = nullptr;
    for (double& x : v) { x = std::strtod(p, &end); if (end == p) return E_INVALIDARG; p = end; }
    long n = std::strtol(p, &end, 10);
    if (end == p || n < 2 || n > 256) return E_INVALIDARG;
    p = end;
    std::vector<D2D1_GRADIENT_STOP> stops;
    stops.reserve(size_t(n));
    for (long i = 0; i < n; ++i) {
        double pos = std::strtod(p, &end); if (end == p) return E_INVALIDARG; p = end;
        unsigned long argb = std::strtoul(p, &end, 16); if (end == p) return E_INVALIDARG; p = end;
        stops.push_back(D2D1::GradientStop(float(std::clamp(pos, 0.0, 1.0)), PathColor(UINT32(argb), 1.f)));
    }
    ComPtr<ID2D1GradientStopCollection> coll;
    HRESULT hr = d2d->CreateGradientStopCollection(stops.data(), UINT32(stops.size()), D2D1_GAMMA_2_2, D2D1_EXTEND_MODE_CLAMP, coll.GetAddressOf());
    if (FAILED(hr)) return hr;
    auto props = D2D1::BrushProperties(std::clamp(opacity, 0.f, 1.f),
        D2D1::Matrix3x2F(float(v[4]), float(v[5]), float(v[6]), float(v[7]), float(v[8]), float(v[9])));
    if (type == 'L') {
        ComPtr<ID2D1LinearGradientBrush> b;
        hr = d2d->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(float(v[0]), float(v[1])), D2D1::Point2F(float(v[2]), float(v[3]))),
            props, coll.Get(), b.GetAddressOf());
        if (SUCCEEDED(hr)) *out = b.Detach();
    } else {
        float r = float(std::hypot(v[2] - v[0], v[3] - v[1]));
        ComPtr<ID2D1RadialGradientBrush> b;
        hr = d2d->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties(D2D1::Point2F(float(v[0]), float(v[1])), D2D1::Point2F(0, 0), r, r),
            props, coll.Get(), b.GetAddressOf());
        if (SUCCEEDED(hr)) *out = b.Detach();
    }
    return hr;
}

HRESULT SceneGraph::PathGeometry(const char* text, UINT32 fillMode, ID2D1PathGeometry** out) {
    if (!text || !out) return E_INVALIDARG;
    *out = nullptr;
    // Cached geometries and stroke styles are only valid with the factory that made them.
    if (m_pathCacheFactory != m_d3d.D2DFactory()) {
        m_pathCache.clear(); m_roundStroke.Reset(); m_dashStroke.Reset(); ResetPenStyles();
        m_pathCacheFactory = m_d3d.D2DFactory();
    }
    std::string key(text);
    key.push_back(fillMode ? 'W' : 'A');
    auto it = m_pathCache.find(key);
    if (it != m_pathCache.end()) { *out = it->second.Get(); (*out)->AddRef(); return S_OK; }
    std::vector<PathSegment> segs;
    if (!ParsePathData(text, segs) || segs.empty()) return E_INVALIDARG;
    ComPtr<ID2D1PathGeometry> geo;
    HRESULT hr = m_d3d.D2DFactory()->CreatePathGeometry(geo.GetAddressOf());
    if (FAILED(hr)) return hr;
    ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(hr = geo->Open(sink.GetAddressOf()))) return hr;
    sink->SetFillMode(fillMode ? D2D1_FILL_MODE_WINDING : D2D1_FILL_MODE_ALTERNATE);
    bool open = false;
    D2D1_POINT_2F cur{0, 0};
    for (const auto& s : segs) {
        switch (s.op) {
        case 'M':
            if (open) sink->EndFigure(D2D1_FIGURE_END_OPEN);
            cur = D2D1::Point2F(s.a[0], s.a[1]);
            sink->BeginFigure(cur, D2D1_FIGURE_BEGIN_FILLED); open = true; break;
        case 'L':
            if (!open) { sink->BeginFigure(cur, D2D1_FIGURE_BEGIN_FILLED); open = true; }
            cur = D2D1::Point2F(s.a[0], s.a[1]); sink->AddLine(cur); break;
        case 'C': {
            if (!open) { sink->BeginFigure(cur, D2D1_FIGURE_BEGIN_FILLED); open = true; }
            D2D1_BEZIER_SEGMENT b{D2D1::Point2F(s.a[0], s.a[1]), D2D1::Point2F(s.a[2], s.a[3]), D2D1::Point2F(s.a[4], s.a[5])};
            sink->AddBezier(&b); cur = b.point3; break; }
        case 'Q': {
            if (!open) { sink->BeginFigure(cur, D2D1_FIGURE_BEGIN_FILLED); open = true; }
            D2D1_QUADRATIC_BEZIER_SEGMENT q{D2D1::Point2F(s.a[0], s.a[1]), D2D1::Point2F(s.a[2], s.a[3])};
            sink->AddQuadraticBezier(&q); cur = q.point2; break; }
        case 'A': {
            if (!open) { sink->BeginFigure(cur, D2D1_FIGURE_BEGIN_FILLED); open = true; }
            D2D1_ARC_SEGMENT a{D2D1::Point2F(s.a[5], s.a[6]), D2D1::SizeF(std::fabs(s.a[0]), std::fabs(s.a[1])), s.a[2],
                s.a[4] != 0 ? D2D1_SWEEP_DIRECTION_CLOCKWISE : D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE,
                s.a[3] != 0 ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL};
            sink->AddArc(&a); cur = a.point; break; }
        case 'Z':
            if (open) { sink->EndFigure(D2D1_FIGURE_END_CLOSED); open = false; } break;
        }
    }
    if (open) sink->EndFigure(D2D1_FIGURE_END_OPEN);
    if (FAILED(hr = sink->Close())) return hr;
    if (m_pathCache.size() > 8192) m_pathCache.clear();   // crude bound: documents rarely hold this many distinct shapes on screen
    m_pathCache.emplace(std::move(key), geo);
    *out = geo.Detach();
    return S_OK;
}

void SceneGraph::DrawNativePath(const NativeDrawCommand& c, bool stroke) {
    auto d2d = m_d3d.D2DContext();
    if (!d2d || !c.textUtf8) return;
    ComPtr<ID2D1PathGeometry> geo;
    if (FAILED(PathGeometry(c.textUtf8, stroke ? 0 : c.fontWeight, geo.GetAddressOf()))) return;
    if (!stroke && c.fontFamilyUtf8 && c.fontFamilyUtf8[0] == 'G') {
        ComPtr<ID2D1Brush> gradient;
        if (SUCCEEDED(CreateGradientBrush(c.fontFamilyUtf8, c.opacity, gradient.GetAddressOf()))) { d2d->FillGeometry(geo.Get(), gradient.Get()); return; }
    }
    ComPtr<ID2D1SolidColorBrush> brush;
    if (FAILED(d2d->CreateSolidColorBrush(PathColor(c.color, c.opacity), brush.GetAddressOf()))) return;
    if (!stroke) { d2d->FillGeometry(geo.Get(), brush.Get()); return; }
    if (!m_roundStroke) {
        auto props = D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND);
        m_d3d.D2DFactory()->CreateStrokeStyle(props, nullptr, 0, m_roundStroke.GetAddressOf());
        auto dash = D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT, D2D1_LINE_JOIN_MITER, 10.f, D2D1_DASH_STYLE_DASH);
        m_d3d.D2DFactory()->CreateStrokeStyle(dash, nullptr, 0, m_dashStroke.GetAddressOf());
    }
    float width = c.thickness > 0 ? c.thickness : 1.f;
    // fontSize >= 100 carries an explicit pen: 100 + cap * 3 + join (cap 0 butt 1 round 2 square; join 0 miter 1 round 2 bevel).
    int capJoin = c.fontSize >= 100.f && c.fontSize < 109.f ? int(c.fontSize - 100.f + 0.5f) : 4;   // 4: round cap, round join
    // A custom dash pattern ("D 4 2 1 2", in stroke widths) replaces the plain dash.
    ID2D1StrokeStyle* style = c.fontFamilyUtf8 && c.fontFamilyUtf8[0] == 'D' ? DashStyle(c.fontFamilyUtf8 + 1, capJoin) : nullptr;
    if (!style && c.fontSize >= 100.f && c.fontSize < 109.f) style = PenStyle(c.italic != 0, capJoin);
    if (!style) style = c.italic ? m_dashStroke.Get() : m_roundStroke.Get();
    d2d->DrawGeometry(geo.Get(), brush.Get(), width, style);
}

ID2D1StrokeStyle* SceneGraph::DashStyle(const char* pattern, int capJoin) {
    if (!pattern || capJoin < 0 || capJoin > 8) return nullptr;
    std::string key = std::to_string(capJoin) + ":" + pattern;
    auto it = m_dashStyles.find(key);
    if (it != m_dashStyles.end()) return it->second.Get();
    std::vector<float> dashes;
    const char* p = pattern;
    char* end = nullptr;
    while (*p) { double v = std::strtod(p, &end); if (end == p) break; if (v >= 0) dashes.push_back(float(v)); p = end; }
    if (dashes.size() < 2 || dashes.size() > 32) return nullptr;
    static const D2D1_CAP_STYLE caps[] = { D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_SQUARE };
    static const D2D1_LINE_JOIN joins[] = { D2D1_LINE_JOIN_MITER_OR_BEVEL, D2D1_LINE_JOIN_ROUND, D2D1_LINE_JOIN_BEVEL };
    auto cap = caps[capJoin / 3];
    // Dashes take the line's cap (round caps turn short dashes into dots, as in CorelDRAW).
    auto props = D2D1::StrokeStyleProperties(cap, cap, cap, joins[capJoin % 3], 10.f, D2D1_DASH_STYLE_CUSTOM);
    ComPtr<ID2D1StrokeStyle> style;
    if (FAILED(m_d3d.D2DFactory()->CreateStrokeStyle(props, dashes.data(), UINT32(dashes.size()), style.GetAddressOf()))) return nullptr;
    if (m_dashStyles.size() > 256) m_dashStyles.clear();
    return m_dashStyles.emplace(std::move(key), style).first->second.Get();
}

ID2D1StrokeStyle* SceneGraph::PenStyle(bool dashed, int capJoin) {
    if (capJoin < 0 || capJoin > 8) return nullptr;
    auto& slot = m_penStyles[dashed ? 1 : 0][capJoin];
    if (!slot) {
        static const D2D1_CAP_STYLE caps[] = { D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_SQUARE };
        // Miter corners fall back to bevel past the miter limit, so sharp angles never spike far out.
        static const D2D1_LINE_JOIN joins[] = { D2D1_LINE_JOIN_MITER_OR_BEVEL, D2D1_LINE_JOIN_ROUND, D2D1_LINE_JOIN_BEVEL };
        auto cap = caps[capJoin / 3];
        auto props = D2D1::StrokeStyleProperties(cap, cap, dashed ? cap : D2D1_CAP_STYLE_FLAT, joins[capJoin % 3], 10.f,
                                                 dashed ? D2D1_DASH_STYLE_DASH : D2D1_DASH_STYLE_SOLID);
        if (FAILED(m_d3d.D2DFactory()->CreateStrokeStyle(props, nullptr, 0, slot.GetAddressOf()))) return nullptr;
    }
    return slot.Get();
}

void SceneGraph::DrawNativeStrokeEllipse(const NativeDrawCommand& c) {
    auto d2d = m_d3d.D2DContext();
    if (!d2d) return;
    ComPtr<ID2D1SolidColorBrush> brush;
    if (FAILED(d2d->CreateSolidColorBrush(PathColor(c.color, c.opacity), brush.GetAddressOf()))) return;
    auto b = c.bounds;
    d2d->DrawEllipse(D2D1::Ellipse(D2D1::Point2F((b.left + b.right) / 2.f, (b.top + b.bottom) / 2.f), (b.right - b.left) / 2.f, (b.bottom - b.top) / 2.f),
        brush.Get(), std::max(0.5f, c.thickness));
}
}
