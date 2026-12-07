// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/platform/win32/native_commands.hpp"
#include <cmath>

namespace iui::win32 {

namespace {
NativeDrawCommand blank(NativeKind k) {
    NativeDrawCommand n{};
    n.kind = static_cast<std::uint32_t>(k);
    n.opacity = 1.f;
    n.thickness = 1.f;
    n.font_size = 14.f;
    return n;
}
NativeRectF rect_of(const Rect& r) { return {r.x, r.y, r.right(), r.bottom()}; }
} // namespace

NativeCommandBlock convert_commands(const std::vector<DrawCommand>& source) {
    NativeCommandBlock out;
    out.commands.reserve(source.size() + 8);
    auto keep = [&](const std::string& s) -> const char* { out.strings.push_back(s); return out.strings.back().c_str(); };

    auto push_transform = [&](const Matrix& m) {
        auto n = blank(NativeKind::PushTransform);
        n.bounds = {m.m11, m.m12, m.m21, m.m22};     // the matrix travels in bounds, thickness and font_size
        n.thickness = m.dx; n.font_size = m.dy;
        out.commands.push_back(n);
    };
    auto pop_transform = [&] { out.commands.push_back(blank(NativeKind::PopTransform)); };

    for (const DrawCommand& c : source) {
        switch (c.kind) {
            case DrawKind::FillRect: {
                auto n = blank(NativeKind::FillRect); n.bounds = rect_of(c.rect); n.color = c.color; n.opacity = c.opacity; n.font_size = c.radius;
                out.commands.push_back(n); break;
            }
            case DrawKind::StrokeRect: {
                auto n = blank(NativeKind::StrokeRect); n.bounds = rect_of(c.rect); n.color = c.color; n.thickness = c.thickness; n.font_size = c.radius;
                out.commands.push_back(n); break;
            }
            case DrawKind::Line: {      // Line: the rect holds the two endpoints as (x, y) and (x + width, y + height)
                auto n = blank(NativeKind::Line); n.bounds = {c.rect.x, c.rect.y, c.rect.x + c.rect.width, c.rect.y + c.rect.height};
                n.color = c.color; n.thickness = c.thickness; out.commands.push_back(n); break;
            }
            case DrawKind::Ellipse: {
                auto n = blank(NativeKind::Ellipse); n.bounds = rect_of(c.rect); n.color = c.color; n.opacity = c.opacity;
                out.commands.push_back(n); break;
            }
            case DrawKind::StrokeEllipse: {
                auto n = blank(NativeKind::StrokeEllipse); n.bounds = rect_of(c.rect); n.color = c.color; n.thickness = c.thickness;
                out.commands.push_back(n); break;
            }
            case DrawKind::Text: {
                auto n = blank(NativeKind::Text); n.bounds = rect_of(c.rect); n.color = c.color; n.font_size = c.font_size;
                n.font_weight = static_cast<std::uint32_t>(c.font_weight); n.italic = c.italic ? 1u : 0u; n.opacity = c.opacity;
                n.text_utf8 = keep(c.text); n.font_family_utf8 = keep(c.family);
                out.commands.push_back(n); break;
            }
            case DrawKind::FillPath: {
                const bool t = !c.transform.is_identity();
                if (t) push_transform(c.transform);
                auto n = blank(NativeKind::FillPath); n.color = c.color; n.opacity = c.opacity;
                n.font_weight = static_cast<std::uint32_t>(c.fill_rule);
                n.text_utf8 = keep(c.path);
                if (!c.gradient.empty()) n.font_family_utf8 = keep(c.gradient);
                out.commands.push_back(n);
                if (t) pop_transform();
                break;
            }
            case DrawKind::StrokePath: {
                const bool t = !c.transform.is_identity();
                if (t) push_transform(c.transform);
                auto n = blank(NativeKind::StrokePath); n.color = c.color; n.thickness = c.thickness; n.opacity = c.opacity;
                n.font_size = c.font_size; n.italic = c.dashed ? 1u : 0u; n.text_utf8 = keep(c.path);
                if (!c.family.empty() && c.family[0] == 'D') n.font_family_utf8 = keep(c.family);
                out.commands.push_back(n);
                if (t) pop_transform();
                break;
            }
            case DrawKind::PushClip: { auto n = blank(NativeKind::PushClip); n.bounds = rect_of(c.rect); out.commands.push_back(n); break; }
            case DrawKind::PopClip: out.commands.push_back(blank(NativeKind::PopClip)); break;
            case DrawKind::RgbaSurface: {
                auto n = blank(NativeKind::RgbaSurface); n.bounds = rect_of(c.rect); n.font_weight = c.surface_id; n.opacity = c.opacity;
                n.image_stretch = static_cast<std::uint32_t>(c.stretch);
                out.commands.push_back(n); break;
            }
            case DrawKind::Image: {
                const bool t = !c.transform.is_identity();
                if (t) push_transform(c.transform);
                auto n = blank(NativeKind::Image); n.bounds = rect_of(c.rect); n.color = c.color; n.opacity = c.opacity;
                n.image_stretch = static_cast<std::uint32_t>(c.stretch); n.text_utf8 = keep(c.text);
                out.commands.push_back(n);
                if (t) pop_transform();
                break;
            }
            case DrawKind::PushLayer: {
                const bool t = (!c.path.empty() || !c.gradient.empty()) && !c.transform.is_identity();
                if (t) push_transform(c.transform);
                auto n = blank(NativeKind::PushLayer); n.opacity = c.opacity;
                n.font_weight = static_cast<std::uint32_t>(c.fill_rule);
                if (c.rect.width > 0.f && c.rect.height > 0.f) n.bounds = rect_of(c.rect);
                if (!c.path.empty()) n.text_utf8 = keep(c.path);
                if (!c.gradient.empty()) n.font_family_utf8 = keep(c.gradient);
                out.commands.push_back(n);
                if (t) pop_transform();
                break;
            }
            case DrawKind::PopLayer: out.commands.push_back(blank(NativeKind::PopLayer)); break;
            case DrawKind::PushTransform: push_transform(c.transform); break;
            case DrawKind::PopTransform: pop_transform(); break;
        }
    }
    return out;
}

std::vector<NativeDirtyRect> to_native_dirty(const std::vector<Rect>& in) {
    std::vector<NativeDirtyRect> out;
    out.reserve(in.size());
    for (const Rect& r : in)
        out.push_back({static_cast<std::int32_t>(std::floor(r.x)), static_cast<std::int32_t>(std::floor(r.y)),
                       static_cast<std::int32_t>(std::ceil(r.right())), static_cast<std::int32_t>(std::ceil(r.bottom()))});
    return out;
}

bool needs_device_recovery(std::int32_t hr) {
    switch (static_cast<std::uint32_t>(hr)) {
        case 0x8899000Cu: /* D2DERR_RECREATE_TARGET */ case 0x88990012u: /* D2DERR_WRONG_FACTORY */
        case 0x887A0005u: /* DXGI_ERROR_DEVICE_REMOVED */ case 0x887A0006u: /* DEVICE_HUNG */
        case 0x887A0007u: /* DEVICE_RESET */ case 0x887A0020u: /* DRIVER_INTERNAL_ERROR */ return true;
        default: return false;
    }
}

} // namespace iui::win32
