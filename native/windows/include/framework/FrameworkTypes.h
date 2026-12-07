// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <windows.h>
#include <unknwn.h>
namespace iui {
struct RectF { float left; float top; float right; float bottom; };
struct MatrixF { float m11,m12,m21,m22,offsetX,offsetY; };
struct DirtyRect { RectF bounds; UINT32 lineIndex; };
struct ShadowF { float offsetX; float offsetY; float blur; float spread; UINT32 color; float opacity; };
enum class SceneNodeKind : UINT32 { Unknown=0, Text=1, Rectangle=2, Image=3, Path=4 };
// Flat immediate command ABI used by the managed retained display-list bridge.
// Strings are UTF-8 pointers owned by the caller for the duration of the call.
enum class NativeDrawKind : UINT32 { FillRect=0, StrokeRect=1, Text=2, Image=3, PushClip=4, PopClip=5, PushTransform=6, PopTransform=7, PushLayer=8, PopLayer=9, Line=10, Ellipse=11, FillPath=12, StrokePath=13, StrokeEllipse=14, RgbaSurface=15 };
// FillPath/StrokePath: textUtf8 holds the path (M/L/C/Q/A/Z, absolute); FillPath uses fontWeight as the fill mode
// (0 alternate, 1 winding); StrokePath uses thickness and italic (1 = dashed). Paths are drawn under the current
// PushTransform, whose matrix travels in bounds (m11,m12,m21,m22) and thickness/fontSize (offsets).
struct NativeDrawCommand {
    UINT32 kind;
    RectF bounds;
    UINT32 color;
    float thickness;
    float fontSize;
    UINT32 fontWeight;
    UINT32 italic;
    const char* textUtf8;
    const char* fontFamilyUtf8;
    UINT32 imageStretch;
    float opacity;
};
static const GUID IID_ISceneNode={0x2b1b9c2e,0x6b3b,0x4b7b,{0x9b,0x7d,0x1b,0x6c,0x9c,0x2e,0x6b,0x3b}};
static const GUID IID_ISceneGraph={0x3c2c0d3f,0x7c4c,0x4c8c,{0x8c,0x4e,0x2c,0x7d,0x0d,0x3f,0x7c,0x4c}};
}
