// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// TextMetrics.cpp
// DirectWrite text measurement for the managed layout engine (wave 2).
//
// The renderer draws text with IDWriteTextFormat(family, weight, style, NORMAL stretch, size, locale "")
// and no wrapping (SceneGraph::DrawNativeText). Measurement uses exactly the same format parameters, so
// a width measured here is the width that will be drawn. Everything is in DIPs, like the renderer.
//
// Exports (stdcall, UTF-16 strings, caller-owned buffers):
//   iUIText_CaretStops  : caret x position before every UTF-16 index of a single unwrapped line,
//                         plus the end position (stops[length] = full advance width).
//   iUIText_FontMetrics : line height and baseline of one line in the given font.
// Both are thread-safe and need no window or device.

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
#include <algorithm>
#include "TextFeatures.h"

using Microsoft::WRL::ComPtr;

namespace {

std::mutex g_mutex;
ComPtr<IDWriteFactory> g_factory;
std::unordered_map<std::wstring, ComPtr<IDWriteTextFormat>> g_formats;

HRESULT EnsureFactory()
{
    if (g_factory) return S_OK;
    return DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
        reinterpret_cast<IUnknown**>(g_factory.GetAddressOf()));
}

// Caller holds g_mutex.
HRESULT GetFormat(const wchar_t* family, float size, UINT32 weight, int italic, IDWriteTextFormat** out)
{
    *out = nullptr;
    HRESULT hr = EnsureFactory();
    if (FAILED(hr)) return hr;
    const std::wstring fam = (family && *family) ? family : L"Segoe UI";
    const UINT32 w = weight ? weight : DWRITE_FONT_WEIGHT_NORMAL;
    const float sz = size > 0 ? size : 14.f;
    const std::wstring key = fam + L"|" + std::to_wstring(w) + L"|" + (italic ? L"1" : L"0") + L"|" + std::to_wstring((int)(sz * 100.f));
    auto it = g_formats.find(key);
    if (it != g_formats.end()) { *out = it->second.Get(); (*out)->AddRef(); return S_OK; }
    ComPtr<IDWriteTextFormat> fmt;
    hr = g_factory->CreateTextFormat(fam.c_str(), nullptr, (DWRITE_FONT_WEIGHT)w,
        italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, sz, L"", fmt.GetAddressOf());
    if (FAILED(hr)) return hr;
    fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    if (g_formats.size() > 256) g_formats.clear();
    g_formats.emplace(key, fmt);
    *out = fmt.Detach();
    return S_OK;
}

} // namespace

extern "C" __declspec(dllexport) HRESULT __stdcall
iUIText_CaretStops(const wchar_t* family, float size, UINT32 weight, int italic,
                   const wchar_t* text, UINT32 length, float* stops)
{
    try {
    if (!stops || (length && !text)) return E_POINTER;
    std::lock_guard<std::mutex> lock(g_mutex);
    ComPtr<IDWriteTextFormat> fmt;
    HRESULT hr = GetFormat(family, size, weight, italic, fmt.GetAddressOf());
    if (FAILED(hr)) return hr;
    if (length == 0) { stops[0] = 0.f; return S_OK; }

    ComPtr<IDWriteTextLayout> layout;
    hr = g_factory->CreateTextLayout(text, length, fmt.Get(), 1.0e7f, 1.0e7f, layout.GetAddressOf());
    if (FAILED(hr)) return hr;

    UINT32 clusterCount = 0;
    hr = layout->GetClusterMetrics(nullptr, 0, &clusterCount);
    if (hr != E_NOT_SUFFICIENT_BUFFER && FAILED(hr)) return hr;
    std::vector<DWRITE_CLUSTER_METRICS> clusters(clusterCount);
    hr = layout->GetClusterMetrics(clusters.data(), clusterCount, &clusterCount);
    if (FAILED(hr)) return hr;

    // Clusters are in logical order; a caret inside a multi-unit cluster (surrogate pair, combining
    // sequence, ligature) stays at the cluster start, the next stop is after the whole cluster.
    float x = 0.f;
    UINT32 pos = 0;
    for (UINT32 c = 0; c < clusterCount && pos < length; ++c) {
        const UINT32 len = std::max<UINT32>(1, clusters[c].length);
        for (UINT32 k = 0; k < len && pos + k < length; ++k) stops[pos + k] = x;
        x += clusters[c].width;
        pos += len;
    }
    for (; pos < length; ++pos) stops[pos] = x;
    stops[length] = x;
    return S_OK;
    } catch (const std::bad_alloc&) { return E_OUTOFMEMORY; } catch (...) { return E_FAIL; }
}

extern "C" __declspec(dllexport) HRESULT __stdcall
iUIText_FontMetrics(const wchar_t* family, float size, UINT32 weight, int italic, float* lineHeight, float* baseline)
{
    try {
    if (!lineHeight || !baseline) return E_POINTER;
    std::lock_guard<std::mutex> lock(g_mutex);
    ComPtr<IDWriteTextFormat> fmt;
    HRESULT hr = GetFormat(family, size, weight, italic, fmt.GetAddressOf());
    if (FAILED(hr)) return hr;
    // A one-line layout reports exactly the line box DrawTextLayout uses for this format,
    // including font fallback and the default line spacing.
    static const wchar_t sample[] = L"Ag";
    ComPtr<IDWriteTextLayout> layout;
    hr = g_factory->CreateTextLayout(sample, 2, fmt.Get(), 1.0e7f, 1.0e7f, layout.GetAddressOf());
    if (FAILED(hr)) return hr;
    DWRITE_LINE_METRICS lm{};
    UINT32 count = 0;
    hr = layout->GetLineMetrics(&lm, 1, &count);
    if (FAILED(hr) || count == 0) return FAILED(hr) ? hr : E_FAIL;
    *lineHeight = lm.height;
    *baseline = lm.baseline;
    return S_OK;
    } catch (const std::bad_alloc&) { return E_OUTOFMEMORY; } catch (...) { return E_FAIL; }
}

// Advance width of one unwrapped run with OpenType features, language and reading direction (the same shaping the
// renderer applies, see TextFeatures.h). Includes trailing spaces, like the caret stops do.
//   features: comma list "liga=0, smcp" (may be null); language: BCP-47 such as "ig" (may be null).
extern "C" __declspec(dllexport) HRESULT __stdcall
iUIText_MeasureEx(const wchar_t* family, float size, UINT32 weight, int italic, const wchar_t* text, UINT32 length,
                  const wchar_t* features, const wchar_t* language, int rtl, float* width)
{
    try {
    if (!width || (length && !text)) return E_POINTER;
    *width = 0.f;
    if (length == 0) return S_OK;
    std::lock_guard<std::mutex> lock(g_mutex);
    HRESULT hr = EnsureFactory();
    if (FAILED(hr)) return hr;
    const std::wstring fam = (family && *family) ? family : L"Segoe UI";
    const UINT32 w = weight ? weight : DWRITE_FONT_WEIGHT_NORMAL;
    const float sz = size > 0 ? size : 14.f;
    ComPtr<IDWriteTextFormat> fmt;
    hr = g_factory->CreateTextFormat(fam.c_str(), nullptr, (DWRITE_FONT_WEIGHT)w,
        italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, sz,
        (language && *language) ? language : L"", fmt.GetAddressOf());
    if (FAILED(hr)) return hr;
    fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    if (rtl) fmt->SetReadingDirection(DWRITE_READING_DIRECTION_RIGHT_TO_LEFT);
    ComPtr<IDWriteTextLayout> layout;
    hr = g_factory->CreateTextLayout(text, length, fmt.Get(), 1.0e7f, 1.0e7f, layout.GetAddressOf());
    if (FAILED(hr)) return hr;
    if (features && *features) iui::ApplyFeatures(g_factory.Get(), layout.Get(), features, length);
    DWRITE_TEXT_METRICS tm{};
    hr = layout->GetMetrics(&tm);
    if (FAILED(hr)) return hr;
    *width = tm.widthIncludingTrailingWhitespace;
    return S_OK;
    } catch (const std::bad_alloc&) { return E_OUTOFMEMORY; } catch (...) { return E_FAIL; }
}
