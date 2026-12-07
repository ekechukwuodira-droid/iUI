// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <windows.h>
#include <cstdint>
#include <string>
#include <vector>
#include "iui/core/base/geometry.hpp"

namespace iui::win32 {

/// Positions the Windows IME composition & candidate window near the active caret rectangle (in client DIPs).
class Win32ImeCandidateHelper {
public:
    static void set_caret_rect(HWND hwnd, const Rect& caret_dips, float dpi_scale);
    static void cancel_composition(HWND hwnd);
};

/// Loads custom .cur/.ani cursor files and creates HCURSOR handles from ARGB pixel buffers.
class Win32CustomCursor {
public:
    static HCURSOR load_from_file(const std::string& utf8_path);
    static HCURSOR create_from_argb(int width, int height, const std::vector<std::uint32_t>& argb, int hot_x, int hot_y);
};

} // namespace iui::win32
