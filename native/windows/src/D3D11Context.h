// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// D3D11Context.h
// Owns the D3D11 device, swapchain (flip-model, so partial-present with
// dirty rects is available), and a D2D1 device context layered on top of the
// same swapchain surface for 2D drawing (text, line backgrounds). Using
// D2D-over-D3D11 rather than raw D3D11 draw calls for v1's text-only content
// is the standard, supported path for accelerated 2D content on Windows and
// is what DirectWrite renders through; a bespoke D3D11 text renderer can
// replace this later without touching ISceneGraph's contract.

#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cstdint>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <d2d1_1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <wincodec.h>

namespace iui {

using Microsoft::WRL::ComPtr;

class D3D11Context
{
public:
    HRESULT Initialize(HWND targetWindow);
    HRESULT Resize(UINT32 width, UINT32 height);
    HRESULT RecreateD2DTarget();
    UINT32 Dpi() const noexcept { return m_dpi; }
    uint64_t DeviceGeneration() const noexcept { return m_deviceGeneration; }

    // Presents the whole back buffer (used as a fallback when the dirty
    // rect list is empty, e.g. after Resize, where a full repaint already
    // happened).
    HRESULT PresentFull();

    // Presents only the given dirty rects (client-space, pixels) via
    // IDXGISwapChain1::Present1 with a DXGI_PRESENT_PARAMETERS dirty-rect
    // list — this is what makes per-line invalidation actually save GPU/
    // compositor work instead of just saving CPU-side draw calls.
    HRESULT PresentDirty(const RECT* dirtyRectsPx, UINT32 count);
    HRESULT RecoverDevice();
    void Shutdown() noexcept;
    HRESULT LastDeviceStatus() const noexcept { return m_lastDeviceStatus; }

    // Retained frame (wave 2). Rendering goes into m_retained, a persistent D2D bitmap the size of the
    // back buffer that keeps its contents between frames; only dirty regions are redrawn into it. The
    // whole bitmap is then copied to the swap chain's back buffer, so FLIP_DISCARD's undefined back
    // buffer never shows, and Present1 gets the dirty rects as a compositor hint.
    ID2D1Bitmap1* RetainedTarget() const { return m_retained.Get(); }
    ID2D1Bitmap1* BackBufferTarget() const { return m_d2dTargetBitmap.Get(); }
    bool RetainedValid() const noexcept { return m_retained && m_retainedValid; }
    void SetRetainedValid(bool valid) noexcept { m_retainedValid = valid; }
    UINT32 PixelWidth() const noexcept { return m_pixelWidth; }
    UINT32 PixelHeight() const noexcept { return m_pixelHeight; }
    // Copies the retained frame onto the back buffer (pixel exact). Leaves the back buffer as target.
    HRESULT BlitRetainedToBackBuffer();

    ID2D1DeviceContext* D2DContext() const { return m_d2dContext.Get(); }
    ID2D1Factory1* D2DFactory() const { return m_d2dFactory.Get(); }
    IDWriteFactory* DWriteFactory() const { return m_dwriteFactory.Get(); }
    ID2D1SolidColorBrush* TextBrush() const { return m_textBrush.Get(); }
    ID2D1SolidColorBrush* BackgroundBrush() const { return m_backgroundBrush.Get(); }
    HWND WindowHandle() const { return m_hwnd; }

private:
    HRESULT CreateDeviceAndSwapChain(HWND targetWindow);
    HRESULT CreateD2DDeviceAndContext();
    HRESULT CreateD2DTargetBitmap();

    HWND m_hwnd = nullptr;
    ComPtr<ID3D11Device> m_d3dDevice;
    ComPtr<ID3D11DeviceContext> m_d3dContext;
    ComPtr<IDXGISwapChain1> m_swapChain;

    ComPtr<ID2D1Factory1> m_d2dFactory;
    ComPtr<ID2D1Device> m_d2dDevice;
    ComPtr<ID2D1DeviceContext> m_d2dContext;
    ComPtr<ID2D1Bitmap1> m_d2dTargetBitmap;
    ComPtr<ID2D1Bitmap1> m_retained;
    bool m_retainedValid = false;
    UINT32 m_pixelWidth = 0;
    UINT32 m_pixelHeight = 0;

    ComPtr<IDWriteFactory> m_dwriteFactory;
    ComPtr<ID2D1SolidColorBrush> m_textBrush;
    ComPtr<ID2D1SolidColorBrush> m_backgroundBrush;
    UINT32 m_dpi = 96;
    uint64_t m_deviceGeneration = 1;
    HRESULT m_lastDeviceStatus = S_OK;
    D3D_FEATURE_LEVEL m_featureLevel = D3D_FEATURE_LEVEL_11_0;
};

} // namespace iui
