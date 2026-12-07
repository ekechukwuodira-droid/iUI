// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
#include "iui/core/base/geometry.hpp"
#include "iui/core/rendering/drawing/drawing.hpp"

namespace iui {

/// One layer of a colour icon: a path filled or stroked in one colour (ARGB). Width is in DIPs at 24 px.
struct IconLayer {
    std::string data;
    Color color = 0xFF2A2F37u;
    bool stroke = false;
    float width = 1.3f;
    bool even_odd = false;
};

/// An icon: either a glyph (stroke/fill/accent paths in caller colours) or full-colour layers.
struct IconDefinition {
    std::string stroke;
    std::string fill;
    std::string accent;
    std::vector<IconLayer> layers;
    bool is_layered() const { return !layers.empty(); }
};

/// Vector icon set on a 24x24 grid.
class Icons {
public:
    static bool has(std::string_view name);
    static const IconDefinition* get(std::string_view name);
    static const std::vector<std::string>& names();

    /// Draws icon `name` into `box` (square, centred). Returns false if unknown.
    static bool draw(DrawingContext& dc, std::string_view name, const Rect& box, Color color,
                     Color accent = 0xFF0067C0u, float stroke_width = 1.6f, bool muted = false);

    /// Dimmed version of a colour (pulled towards light grey, alpha preserved).
    static Color mute(Color argb);
};

/// CPU 4x4 supersampled vector icon rasterizer (for cursors, window/file icons).
class IconRasterizer {
public:
    static std::vector<std::uint32_t> render(std::string_view name, int size, Color color = 0xFF1F2328u,
                                             Color accent = 0xFF0067C0u, float stroke_width = 1.6f);
    static void draw(std::vector<std::uint32_t>& image, int width, int height, const IconDefinition& icon,
                     float x, float y, float size, Color color = 0xFF1F2328u,
                     Color accent = 0xFF0067C0u, float stroke_width = 1.6f);
    static void halo(std::vector<std::uint32_t>& image, int width, int height, int radius = 1, Color halo_color = 0xFFFFFFFFu);
    static std::uint32_t over(std::uint32_t src, std::uint32_t dst);
};

namespace detail {
const std::unordered_map<std::string, IconDefinition>& icon_map();
const std::vector<std::string>& icon_names();
} // namespace detail

} // namespace iui
