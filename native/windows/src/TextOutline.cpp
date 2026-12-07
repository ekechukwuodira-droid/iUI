// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// TextOutline.cpp
// Glyph outlines of one line of text as path data ("M x y L x y C x1 y1 x2 y2 x y Z"), laid out by DirectWrite with
// the same text format as the renderer (SceneGraph::DrawNativeText), so exported text (PDF) matches the screen:
// same kerning, same font fallback. Coordinates are DIPs relative to the top-left of the layout box.
//
// Export (stdcall): iUIText_Outline(family, size, weight, italic, text, out, capacity)
//   returns the length the path needs (excluding the terminator); fills `out` when capacity is large enough.
//   Negative return: an HRESULT error.

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include "TextFeatures.h"

using Microsoft::WRL::ComPtr;

namespace {

std::mutex g_outlineMutex;
ComPtr<IDWriteFactory> g_outlineFactory;

void Num(std::string& s, float v)
{
    char b[32];
    std::snprintf(b, sizeof b, "%.3f", v);
    // trim trailing zeros to keep paths short
    char* e = b + std::strlen(b) - 1;
    while (e > b && *e == '0') *e-- = 0;
    if (*e == '.') *e = 0;
    s += b;
}

class OutlineSink final : public ID2D1SimplifiedGeometrySink
{
public:
    std::string Path;
    float Dx = 0, Dy = 0;
    ULONG __stdcall AddRef() override { return 1; }
    ULONG __stdcall Release() override { return 1; }
    HRESULT __stdcall QueryInterface(REFIID iid, void** out) override
    {
        if (iid == __uuidof(IUnknown) || iid == __uuidof(ID2D1SimplifiedGeometrySink)) { *out = this; return S_OK; }
        *out = nullptr; return E_NOINTERFACE;
    }
    void __stdcall SetFillMode(D2D1_FILL_MODE) override {}
    void __stdcall SetSegmentFlags(D2D1_PATH_SEGMENT) override {}
    void __stdcall BeginFigure(D2D1_POINT_2F p, D2D1_FIGURE_BEGIN) override { Path += "M "; Pt(p); }
    void __stdcall AddLines(const D2D1_POINT_2F* pts, UINT32 n) override { for (UINT32 i = 0; i < n; ++i) { Path += "L "; Pt(pts[i]); } }
    void __stdcall AddBeziers(const D2D1_BEZIER_SEGMENT* b, UINT32 n) override
    {
        for (UINT32 i = 0; i < n; ++i) { Path += "C "; Pt(b[i].point1); Pt(b[i].point2); Pt(b[i].point3); }
    }
    void __stdcall EndFigure(D2D1_FIGURE_END) override { Path += "Z "; }
    HRESULT __stdcall Close() override { return S_OK; }
private:
    void Pt(D2D1_POINT_2F p) { Num(Path, p.x + Dx); Path += ' '; Num(Path, p.y + Dy); Path += ' '; }
};

class OutlineRenderer final : public IDWriteTextRenderer
{
public:
    OutlineSink Sink;
    ULONG __stdcall AddRef() override { return 1; }
    ULONG __stdcall Release() override { return 1; }
    HRESULT __stdcall QueryInterface(REFIID iid, void** out) override
    {
        if (iid == __uuidof(IUnknown) || iid == __uuidof(IDWritePixelSnapping) || iid == __uuidof(IDWriteTextRenderer)) { *out = this; return S_OK; }
        *out = nullptr; return E_NOINTERFACE;
    }
    HRESULT __stdcall IsPixelSnappingDisabled(void*, BOOL* disabled) override { *disabled = TRUE; return S_OK; }
    HRESULT __stdcall GetCurrentTransform(void*, DWRITE_MATRIX* m) override { *m = DWRITE_MATRIX{1, 0, 0, 1, 0, 0}; return S_OK; }
    HRESULT __stdcall GetPixelsPerDip(void*, FLOAT* p) override { *p = 1.f; return S_OK; }
    HRESULT __stdcall DrawGlyphRun(void*, FLOAT x, FLOAT y, DWRITE_MEASURING_MODE, const DWRITE_GLYPH_RUN* run,
                                   const DWRITE_GLYPH_RUN_DESCRIPTION*, IUnknown*) override
    {
        if (!run || !run->fontFace || run->glyphCount == 0) return S_OK;
        Sink.Dx = x; Sink.Dy = y;
        return run->fontFace->GetGlyphRunOutline(run->fontEmSize, run->glyphIndices, run->glyphAdvances, run->glyphOffsets,
            run->glyphCount, run->isSideways, (run->bidiLevel % 2) != 0, &Sink);
    }
    HRESULT __stdcall DrawUnderline(void*, FLOAT, FLOAT, const DWRITE_UNDERLINE*, IUnknown*) override { return S_OK; }
    HRESULT __stdcall DrawStrikethrough(void*, FLOAT, FLOAT, const DWRITE_STRIKETHROUGH*, IUnknown*) override { return S_OK; }
    HRESULT __stdcall DrawInlineObject(void*, FLOAT, FLOAT, IDWriteInlineObject*, BOOL, BOOL, IUnknown*) override { return S_OK; }
};

} // namespace

extern "C" __declspec(dllexport) int __stdcall
iUIText_Outline(const wchar_t* family, float size, UINT32 weight, int italic, const wchar_t* text, char* out, int capacity)
{
    try {
    if (!text) return static_cast<int>(E_POINTER);
    std::lock_guard<std::mutex> l(g_outlineMutex);
    HRESULT hr = S_OK;
    if (!g_outlineFactory)
    {
        hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(g_outlineFactory.GetAddressOf()));
        if (FAILED(hr)) return static_cast<int>(hr);
    }
    // Same parameters as SceneGraph::DrawNativeText (including OpenType features, language and RTL via U+001F).
    const iui::TextSpec spec = iui::ParseTextSpec((family && *family) ? std::wstring(family) : std::wstring(), L"Segoe UI");
    ComPtr<IDWriteTextFormat> fmt;
    hr = g_outlineFactory->CreateTextFormat(spec.family.c_str(), nullptr,
        static_cast<DWRITE_FONT_WEIGHT>(weight ? weight : DWRITE_FONT_WEIGHT_NORMAL),
        italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
        size > 0 ? size : 14.f, spec.language.c_str(), fmt.GetAddressOf());
    if (FAILED(hr)) return static_cast<int>(hr);
    fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    if (spec.rtl) { fmt->SetReadingDirection(DWRITE_READING_DIRECTION_RIGHT_TO_LEFT); fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING); }
    const UINT32 len = static_cast<UINT32>(wcslen(text));
    ComPtr<IDWriteTextLayout> layout;
    hr = g_outlineFactory->CreateTextLayout(text, len, fmt.Get(), 100000.f, 100000.f, layout.GetAddressOf());
    if (FAILED(hr)) return static_cast<int>(hr);
    iui::ApplyFeatures(g_outlineFactory.Get(), layout.Get(), spec.features, len);
    OutlineRenderer renderer;
    hr = layout->Draw(nullptr, &renderer, 0.f, 0.f);
    if (FAILED(hr)) return static_cast<int>(hr);
    const auto& path = renderer.Sink.Path;
    const int needed = static_cast<int>(path.size());
    if (out && capacity > needed) { std::memcpy(out, path.c_str(), path.size() + 1); }
    return needed;
    } catch (const std::bad_alloc&) { return static_cast<int>(E_OUTOFMEMORY); } catch (...) { return static_cast<int>(E_FAIL); }
}
