// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// Pure functions that turn Win32 message parameters into iUI input values. No <windows.h>: they build and test on any OS,
// and the Win32 window host calls them. (Windows connector: pure part.)
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <vector>
#include <utility>
#include "iui/core/input/types/input_types.hpp"

namespace iui::win32 {

// Mouse-message wParam key-state flags (guarded against WinUser.h macros on Windows builds).
#ifndef MK_LBUTTON
inline constexpr int MK_LBUTTON = 0x0001;
#endif
#ifndef MK_RBUTTON
inline constexpr int MK_RBUTTON = 0x0002;
#endif
#ifndef MK_SHIFT
inline constexpr int MK_SHIFT = 0x0004;
#endif
#ifndef MK_CONTROL
inline constexpr int MK_CONTROL = 0x0008;
#endif
#ifndef MK_MBUTTON
inline constexpr int MK_MBUTTON = 0x0010;
#endif
#ifndef MK_XBUTTON1
inline constexpr int MK_XBUTTON1 = 0x0020;
#endif
#ifndef MK_XBUTTON2
inline constexpr int MK_XBUTTON2 = 0x0040;
#endif
// POINTER_FLAGS and PEN_FLAGS / PEN_MASK (WinUser.h).
#ifndef POINTER_FLAG_INRANGE
inline constexpr std::uint32_t POINTER_FLAG_INRANGE = 0x2;
#endif
#ifndef POINTER_FLAG_INCONTACT
inline constexpr std::uint32_t POINTER_FLAG_INCONTACT = 0x4;
#endif
#ifndef POINTER_FLAG_CANCELED
inline constexpr std::uint32_t POINTER_FLAG_CANCELED = 0x8000;
#endif
#ifndef PEN_FLAG_BARREL
inline constexpr std::uint32_t PEN_FLAG_BARREL = 0x1;
#endif
#ifndef PEN_FLAG_INVERTED
inline constexpr std::uint32_t PEN_FLAG_INVERTED = 0x2;
#endif
#ifndef PEN_FLAG_ERASER
inline constexpr std::uint32_t PEN_FLAG_ERASER = 0x4;
#endif
#ifndef PEN_MASK_PRESSURE
inline constexpr std::uint32_t PEN_MASK_PRESSURE = 0x1;
#endif

struct KeyLParam { bool is_repeat, is_extended; int scan_code; };

/// Converts a virtual-key code. Unknown codes map to Keys::None.
Keys key_from_virtual_key(int vk);
/// WM_KEYDOWN/WM_KEYUP lParam: repeat flag (bit 30), extended (bit 24), scan code (bits 16-23).
KeyLParam parse_key_lparam(std::int64_t lparam);
PointerButtons buttons_from_wparam(std::int64_t wparam);
inline bool shift_from_wparam(std::int64_t w) { return (w & MK_SHIFT) != 0; }
inline bool ctrl_from_wparam(std::int64_t w) { return (w & MK_CONTROL) != 0; }
/// WM_XBUTTONDOWN/UP: HIWORD(wParam) is 1 for XBUTTON1, 2 for XBUTTON2.
PointerButton xbutton_from_wparam(std::int64_t wparam);
/// Signed client coordinates packed in a mouse-message lParam (physical pixels).
std::pair<int, int> point_from_lparam(std::int64_t lparam);
/// WM_MOUSEWHEEL/WM_MOUSEHWHEEL: signed HIWORD(wParam), 120 per notch.
int wheel_delta_from_wparam(std::int64_t wparam);
/// Physical pixels to device-independent pixels.
Point to_dips(float x, float y, float dpi_scale);
PointerButtons to_flag(PointerButton b);
/// Pen pressure 0..1024 to 0..1; without a pressure sensor, 0.5 in contact and 0 hovering.
float pen_pressure(std::uint32_t pressure, std::uint32_t pen_mask, bool in_contact);
inline bool pen_is_eraser(std::uint32_t pen_flags) { return (pen_flags & (PEN_FLAG_INVERTED | PEN_FLAG_ERASER)) != 0; }
inline bool pen_barrel(std::uint32_t pen_flags) { return (pen_flags & PEN_FLAG_BARREL) != 0; }
/// Maps a HIMETRIC pen position to sub-pixel screen coordinates using GetPointerDeviceRects' rectangles.
std::optional<std::pair<float, float>> himetric_to_screen(int him_x, int him_y, int dev_l, int dev_t, int dev_r, int dev_b,
                                                          int disp_l, int disp_t, int disp_r, int disp_b);

/// Parses GDI RGNDATA (RGNDATAHEADER + RECTs) into rectangles {left, top, right, bottom} in pixels.
std::vector<std::array<int, 4>> parse_region_rects(const std::uint8_t* data, std::size_t size);

} // namespace iui::win32
