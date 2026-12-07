// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// Win32 style bits for each window kind. Pure, so it is testable without a desktop.
#pragma once
#include <cstdint>
#include <utility>
#include "iui/core/window/window.hpp"

namespace iui::win32 {

#ifndef WS_OVERLAPPED
inline constexpr std::uint32_t WS_OVERLAPPED = 0x00000000;
#endif
#ifndef WS_POPUP
inline constexpr std::uint32_t WS_POPUP = 0x80000000;
#endif
#ifndef WS_CAPTION
inline constexpr std::uint32_t WS_CAPTION = 0x00C00000;
#endif
#ifndef WS_SYSMENU
inline constexpr std::uint32_t WS_SYSMENU = 0x00080000;
#endif
#ifndef WS_THICKFRAME
inline constexpr std::uint32_t WS_THICKFRAME = 0x00040000;
#endif
#ifndef WS_MINIMIZEBOX
inline constexpr std::uint32_t WS_MINIMIZEBOX = 0x00020000;
#endif
#ifndef WS_MAXIMIZEBOX
inline constexpr std::uint32_t WS_MAXIMIZEBOX = 0x00010000;
#endif
#ifndef WS_BORDER
inline constexpr std::uint32_t WS_BORDER = 0x00800000;
#endif
#ifndef WS_OVERLAPPEDWINDOW
inline constexpr std::uint32_t WS_OVERLAPPEDWINDOW = 0x00CF0000;
#endif
#ifndef WS_CLIPCHILDREN
inline constexpr std::uint32_t WS_CLIPCHILDREN = 0x02000000;
#endif
#ifndef WS_EX_TOPMOST
inline constexpr std::uint32_t WS_EX_TOPMOST = 0x00000008;
#endif
#ifndef WS_EX_TOOLWINDOW
inline constexpr std::uint32_t WS_EX_TOOLWINDOW = 0x00000080;
#endif
#ifndef WS_EX_APPWINDOW
inline constexpr std::uint32_t WS_EX_APPWINDOW = 0x00040000;
#endif
#ifndef WS_EX_DLGMODALFRAME
inline constexpr std::uint32_t WS_EX_DLGMODALFRAME = 0x00000001;
#endif
#ifndef WS_EX_NOACTIVATE
inline constexpr std::uint32_t WS_EX_NOACTIVATE = 0x08000000;
#endif
#ifndef WS_EX_WINDOWEDGE
inline constexpr std::uint32_t WS_EX_WINDOWEDGE = 0x00000100;
#endif

/// (style, ex_style) for the window options.
std::pair<std::uint32_t, std::uint32_t> compute_window_styles(const WindowOptions& o);

} // namespace iui::win32
