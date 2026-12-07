// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// The flat command ABI of the native Direct2D renderer (iUI.Native.dll) and the conversion from an iui DisplayList.
// No <windows.h>: the layout is mirrored with fixed-width types, so the conversion is testable on any OS.
#pragma once
#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>
#include "iui/core/rendering/display_list/display_list.hpp"

namespace iui::win32 {

/// Mirrors native/windows/include/framework/FrameworkTypes.h `NativeDrawKind`.
enum class NativeKind : std::uint32_t {
    FillRect = 0, StrokeRect = 1, Text = 2, Image = 3, PushClip = 4, PopClip = 5, PushTransform = 6, PopTransform = 7,
    PushLayer = 8, PopLayer = 9, Line = 10, Ellipse = 11, FillPath = 12, StrokePath = 13, StrokeEllipse = 14, RgbaSurface = 15,
};

struct NativeRectF { float left, top, right, bottom; };

/// Mirrors `NativeDrawCommand`. Strings are UTF-8 owned by the caller for the duration of the render call.
struct NativeDrawCommand {
    std::uint32_t kind;
    NativeRectF bounds;
    std::uint32_t color;
    float thickness;
    float font_size;                 // FillRect/StrokeRect: corner radius; PushTransform: matrix offset y
    std::uint32_t font_weight;       // Text: weight; FillPath: fill mode (0 alternate, 1 winding); RgbaSurface: surface id
    std::uint32_t italic;            // Text: italic; StrokePath: 1 = dashed
    const char* text_utf8;           // Text: the text; FillPath/StrokePath: path data
    const char* font_family_utf8;
    std::uint32_t image_stretch;     // RgbaSurface: 0 = nearest neighbour, otherwise linear
    float opacity;
};

struct NativeDirtyRect { std::int32_t left, top, right, bottom; };   // Win32 RECT

/// Converted commands plus the string storage they point into. Keep alive until the render call returns.
struct NativeCommandBlock {
    std::vector<NativeDrawCommand> commands;
    std::deque<std::string> strings;
};

/// Converts a display list (DIP coordinates; the native renderer applies the window's DPI) to native commands.
/// Paths with a transform are wrapped in PushTransform/PopTransform, as the native renderer expects.
NativeCommandBlock convert_commands(const std::vector<DrawCommand>& commands);

/// Dirty rectangles in physical pixels, expanded to whole pixels.
std::vector<NativeDirtyRect> to_native_dirty(const std::vector<Rect>& dirty_px);

/// ABI version checked against iUINativeRenderer_GetAbiVersion when present.
constexpr std::uint32_t kNativeAbiVersion = 1;

/// Overflow-safe validation of an RGBA pixel upload buffer and stride before crossing the native ABI.
inline bool validate_rgba_upload(std::uint32_t width, std::uint32_t height, std::size_t buffer_bytes,
                                 std::uint32_t stride, std::uint32_t& resolved_stride) noexcept {
    if (width == 0 || height == 0) return false;
    const std::uint64_t row_bytes = static_cast<std::uint64_t>(width) * 4u;
    if (row_bytes > 0xFFFFFFFFull) return false;
    const std::uint32_t effective_stride = (stride == 0) ? static_cast<std::uint32_t>(row_bytes) : stride;
    if (static_cast<std::uint64_t>(effective_stride) < row_bytes) return false;
    const std::uint64_t required = static_cast<std::uint64_t>(height - 1u) * static_cast<std::uint64_t>(effective_stride) + row_bytes;
    if (static_cast<std::uint64_t>(buffer_bytes) < required) return false;
    resolved_stride = effective_stride;
    return true;
}

/// Only a lost device warrants rebuilding the renderer; ordinary call errors just fail this frame.
bool needs_device_recovery(std::int32_t hresult);
constexpr std::int32_t kERetry = static_cast<std::int32_t>(0x80040201);   // native already rebuilt the device: draw again

} // namespace iui::win32
