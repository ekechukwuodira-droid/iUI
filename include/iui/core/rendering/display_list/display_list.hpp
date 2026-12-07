// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>
#include "iui/core/base/geometry.hpp"

namespace iui {

enum class FillRule { EvenOdd = 0, NonZero = 1 };

enum class DrawKind {
    FillRect,
    StrokeRect,
    Line,
    Ellipse,
    StrokeEllipse,
    Text,
    FillPath,
    StrokePath,
    PushClip,
    PopClip,
    RgbaSurface,
    Image,
    PushLayer,
    PopLayer,
    PushTransform,
    PopTransform
};

using DrawCommandKind = DrawKind;

/// One retained draw operation. A render backend (Direct2D, Skia, software...) turns a DisplayList into pixels.
struct DrawCommand {
    DrawKind kind = DrawKind::FillRect;
    Rect rect{};                 // Line: (x,y) -> (x+width, y+height) endpoints
    Color color = 0;
    float opacity = 1, thickness = 1, radius = 0, font_size = 12, font_weight = 400;
    bool italic = false;
    bool dashed = false;
    FillRule fill_rule = FillRule::NonZero;
    StretchMode stretch = StretchMode::Uniform;
    std::string text, family = "Segoe UI", path, gradient;
    std::uint32_t surface_id = 0;
    Matrix transform{};
};

class DisplayList {
public:
    void add(DrawCommand c) { commands_.push_back(std::move(c)); }
    const std::vector<DrawCommand>& commands() const { return commands_; }
    void clear() { commands_.clear(); }
    bool empty() const { return commands_.empty(); }
    std::size_t size() const { return commands_.size(); }
    std::size_t count(DrawKind k) const {
        std::size_t n = 0;
        for (const auto& c : commands_) n += c.kind == k;
        return n;
    }
private:
    std::vector<DrawCommand> commands_;
};

} // namespace iui
