// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "iui/core/base/geometry.hpp"
#include "iui/core/platform/platform.hpp"
#include "iui/core/text/text.hpp"

namespace iui {

/// Installed font families from the active platform's IFontCatalog, with a portable fallback list.
class InstalledFonts {
public:
    static const std::vector<std::string>& fallback();
    static const std::vector<std::string>& families();
    static std::string source();
    static void refresh();
    static bool is_installed(std::string_view family);
};

/// Glyph outlines of a line of text as M/L/C/Z path data, backed by ITextOutlineProvider.
class TextOutlines {
public:
    static bool is_available();
    static std::optional<std::string> get(const std::string& text, const std::string& family,
                                          float size, int weight = 400, bool italic = false);
    /// Scales and shifts M/L/C/Z path data: (x, y) -> (x * scale + dx, y * scale + dy).
    static std::string transform(std::string_view data, double scale, double dx, double dy);
};

} // namespace iui
