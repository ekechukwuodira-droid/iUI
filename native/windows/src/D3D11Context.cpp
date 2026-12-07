// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "D3D11Context.h"
#include <algorithm>
#include <vector>
#include <algorithm>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")

namespace iui {

HRESULT D3D11Context::Initialize(HWND targetWindow)
{
    m_hwnd = targetWindow;
    m_dpi = GetDpiForWindow(targetWindow);

    HRESULT hr = CreateDeviceAndSwapChain(targetWindow);
    if (FAILED(hr)) return hr;

    hr = CreateD2DDeviceAndContext();
    if (FAILED(hr)) return hr;

    hr = CreateD2DTargetBitmap();
    if (FAILED(hr)) return hr;

    hr = DWriteCreateFactory(
        DWRITE_FACTORY_TYPE_SHARED,
        __uuidof(IDWriteFactory),
        reinterpret_cast<IUnknown**>(m_dwriteFactory.GetAddressOf()));
    if (FAILED(hr)) return hr;

    hr = m_d2dContext->CreateSolidColorBrush(
        D2D1::ColorF(D2D1::ColorF::Black), m_textBrush.GetAddressOf());
    if (FAILED(hr)) return hr;

    hr = m_d2dContext->CreateSolidColorBrush(
        D2D1::ColorF(D2D1::ColorF::White), m_backgroundBrush.GetAddressOf());
    return hr;
}

HRESULT D3D11Context::CreateDeviceAndSwapChain(HWND targetWindow)
{
    UINT deviceFlags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
#if defined(_DEBUG)
    deviceFlags |= D3D11_CREATE_DEVICE_DEBUG;
#endif

    D3D_FEATURE_LEVEL featureLevel{};
    HRESULT hr = D3D11CreateDevice(
        nullptr,
        D3D_DRIVER_TYPE_HARDWARE,
        nullptr,
        deviceFlags,
        nullptr, 0,
        D3D11_SDK_VERSION,
        m_d3dDevice.GetAddressOf(),
        &featureLevel,
        m_d3dContext.GetAddressOf());
    if (FAILED(hr))
    {
        // Production fallback for machines without a usable hardware adapter.
        m_d3dDevice.Reset();
        m_d3dContext.Reset();
        hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, deviceFlags & ~D3D11_CREATE_DEVICE_DEBUG,
            nullptr, 0, D3D11_SDK_VERSION, m_d3dDevice.GetAddressOf(), &featureLevel, m_d3dContext.GetAddressOf());
    }
    if (FAILED(hr)) return hr;
    m_featureLevel = featureLevel;

    ComPtr<IDXGIDevice> dxgiDevice;
    hr = m_d3dDevice.As(&dxgiDevice);
    if (FAILED(hr)) return hr;

    ComPtr<IDXGIAdapter> dxgiAdapter;
    hr = dxgiDevice->GetAdapter(dxgiAdapter.GetAddressOf());
    if (FAILED(hr)) return hr;

    ComPtr<IDXGIFactory2> dxgiFactory;
    hr = dxgiAdapter->GetParent(IID_PPV_ARGS(dxgiFactory.GetAddressOf()));
    if (FAILED(hr)) return hr;

    RECT clientRect{};
    GetClientRect(targetWindow, &clientRect);

    DXGI_SWAP_CHAIN_DESC1 swapChainDesc{};
    swapChainDesc.Width = std::max<LONG>(1, clientRect.right - clientRect.left);
    swapChainDesc.Height = std::max<LONG>(1, clientRect.bottom - clientRect.top);
    swapChainDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    swapChainDesc.SampleDesc.Count = 1;
    swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    swapChainDesc.BufferCount = 2;
    // Flip-model swap effect is required for IDXGISwapChain1::Present1's
    // dirty-rect parameter to actually elide compositor work for unchanged
    // regions -- this is why per-line invalidation matters end to end and
    // not just as a CPU-side optimization.
    swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

    hr = dxgiFactory->CreateSwapChainForHwnd(
        m_d3dDevice.Get(),
        targetWindow,
        &swapChainDesc,
        nullptr,
        nullptr,
        m_swapChain.GetAddressOf());
    return hr;
}

HRESULT D3D11Context::CreateD2DDeviceAndContext()
{
    if (!m_d3dDevice) return E_NOT_VALID_STATE;
    if (m_d2dContext) return S_OK;

    D2D1_FACTORY_OPTIONS options{};
#if defined(_DEBUG)
    options.debugLevel = D2D1_DEBUG_LEVEL_INFORMATION;
#endif

    HRESULT hr = D2D1CreateFactory(
        D2D1_FACTORY_TYPE_SINGLE_THREADED, options, m_d2dFactory.GetAddressOf());
    if (FAILED(hr))
    {
        options.debugLevel = D2D1_DEBUG_LEVEL_NONE;
        hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, options, m_d2dFactory.GetAddressOf());
    }
    if (FAILED(hr)) return hr;

    ComPtr<IDXGIDevice> dxgiDevice;
    hr = m_d3dDevice.As(&dxgiDevice);
    if (FAILED(hr)) return hr;

    hr = m_d2dFactory->CreateDevice(dxgiDevice.Get(), m_d2dDevice.GetAddressOf());
    if (FAILED(hr)) return hr;

    return m_d2dDevice->CreateDeviceContext(
        D2D1_DEVICE_CONTEXT_OPTIONS_NONE, m_d2dContext.GetAddressOf());
}

HRESULT D3D11Context::CreateD2DTargetBitmap()
{
    if (!m_d2dContext || !m_swapChain) return E_NOT_VALID_STATE;

    ComPtr<IDXGISurface> backBufferSurface;
    HRESULT hr = m_swapChain->GetBuffer(0, IID_PPV_ARGS(backBufferSurface.GetAddressOf()));
    if (FAILED(hr)) return hr;

    // Per-monitor DPI: the target bitmap and the context carry the window's DPI, so every
    // D2D/DirectWrite coordinate (bounds, font sizes, stroke widths) is in DIPs and scales
    // crisply. At 96 DPI this is identical to the previous pixel-space behaviour.
    const float dpi = static_cast<float>(m_dpi ? m_dpi : 96);
    D2D1_BITMAP_PROPERTIES1 bitmapProps = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        dpi, dpi);

    hr = m_d2dContext->CreateBitmapFromDxgiSurface(
        backBufferSurface.Get(), &bitmapProps, m_d2dTargetBitmap.GetAddressOf());
    if (FAILED(hr)) return hr;

    // The retained frame matches the back buffer in pixels, format and DPI, so copying it across is
    // a 1:1 pixel copy. It starts invalid: the first frame after create/resize/recovery is drawn in full.
    const auto px = m_d2dTargetBitmap->GetPixelSize();
    m_pixelWidth = px.width;
    m_pixelHeight = px.height;
    m_retained.Reset();
    m_retainedValid = false;
    D2D1_BITMAP_PROPERTIES1 retainedProps = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        dpi, dpi);
    hr = m_d2dContext->CreateBitmap(D2D1::SizeU(std::max<UINT32>(1, px.width), std::max<UINT32>(1, px.height)),
        nullptr, 0, &retainedProps, m_retained.GetAddressOf());
    if (FAILED(hr)) return hr;

    m_d2dContext->SetTarget(m_d2dTargetBitmap.Get());
    m_d2dContext->SetDpi(dpi, dpi);
    return S_OK;
}

HRESULT D3D11Context::BlitRetainedToBackBuffer()
{
    if (!m_d2dContext || !m_retained || !m_d2dTargetBitmap) return E_NOT_VALID_STATE;
    m_d2dContext->SetTarget(m_d2dTargetBitmap.Get());
    m_d2dContext->BeginDraw();
    m_d2dContext->SetTransform(D2D1::Matrix3x2F::Identity());
    // COPY blend + nearest-neighbour at identical size/DPI = an exact pixel copy of the retained frame.
    m_d2dContext->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_COPY);
    const auto size = m_retained->GetSize(); // DIPs
    m_d2dContext->DrawBitmap(m_retained.Get(), D2D1::RectF(0, 0, size.width, size.height), 1.0f,
        D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR, nullptr);
    m_d2dContext->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_SOURCE_OVER);
    return m_d2dContext->EndDraw();
}

HRESULT D3D11Context::RecreateD2DTarget()
{
    if (!m_d3dDevice || !m_swapChain || !m_d2dContext) return E_NOT_VALID_STATE;
    m_d2dContext->SetTarget(nullptr);
    m_d2dTargetBitmap.Reset();
    m_retained.Reset();
    m_retainedValid = false;
    ++m_deviceGeneration;
    return CreateD2DTargetBitmap();
}

HRESULT D3D11Context::Resize(UINT32 width, UINT32 height)
{
    if (!m_swapChain || !m_d2dContext) return E_NOT_VALID_STATE;

    m_d2dContext->SetTarget(nullptr);
    m_d2dTargetBitmap.Reset();
    m_retained.Reset();
    m_retainedValid = false;

    HRESULT hr = m_swapChain->ResizeBuffers(
        0, width, height, DXGI_FORMAT_UNKNOWN, 0);
    if (FAILED(hr)) return hr;

    m_dpi = GetDpiForWindow(m_hwnd);
    ++m_deviceGeneration;
    return CreateD2DTargetBitmap();
}

HRESULT D3D11Context::PresentFull()
{
    if (!m_swapChain) return E_NOT_VALID_STATE;
    auto hr = m_swapChain->Present(1, 0);
    m_lastDeviceStatus = hr;
    return hr;
}

HRESULT D3D11Context::RecoverDevice()
{
    if (!m_hwnd) return E_NOT_VALID_STATE;
    m_d2dContext.Reset(); m_d2dTargetBitmap.Reset(); m_retained.Reset(); m_retainedValid = false; m_d2dDevice.Reset(); m_d2dFactory.Reset();
    m_dwriteFactory.Reset(); m_textBrush.Reset(); m_backgroundBrush.Reset(); m_swapChain.Reset(); m_d3dContext.Reset(); m_d3dDevice.Reset();
    auto hr = CreateDeviceAndSwapChain(m_hwnd); if (FAILED(hr)) { m_lastDeviceStatus=hr; return hr; }
    hr = CreateD2DDeviceAndContext(); if (FAILED(hr)) { m_lastDeviceStatus=hr; return hr; }
    hr = CreateD2DTargetBitmap(); if (FAILED(hr)) { m_lastDeviceStatus=hr; return hr; }
    hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),reinterpret_cast<IUnknown**>(m_dwriteFactory.GetAddressOf()));
    if (FAILED(hr)) { m_lastDeviceStatus=hr; return hr; }
    hr = m_d2dContext->CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::Black),m_textBrush.GetAddressOf()); if (FAILED(hr)) {m_lastDeviceStatus=hr;return hr;}
    hr = m_d2dContext->CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::White),m_backgroundBrush.GetAddressOf());
    if (SUCCEEDED(hr)) { ++m_deviceGeneration; }
    m_lastDeviceStatus=hr;
    return hr;
}

void D3D11Context::Shutdown() noexcept
{
    if (m_d2dContext) m_d2dContext->SetTarget(nullptr);
    m_backgroundBrush.Reset();
    m_textBrush.Reset();
    m_dwriteFactory.Reset();
    m_retained.Reset();
    m_retainedValid = false;
    m_d2dTargetBitmap.Reset();
    m_d2dContext.Reset();
    m_d2dDevice.Reset();
    m_d2dFactory.Reset();
    m_swapChain.Reset();
    m_d3dContext.Reset();
    m_d3dDevice.Reset();
    m_hwnd = nullptr;
}

HRESULT D3D11Context::PresentDirty(const RECT* dirtyRectsPx, UINT32 count)
{
    if (!m_swapChain) return E_NOT_VALID_STATE;
    if (count == 0)
    {
        return PresentFull();
    }

    ComPtr<IDXGISwapChain1> swapChain1;
    HRESULT hr = m_swapChain.As(&swapChain1);
    if (FAILED(hr)) return PresentFull();

    // Dirty rectangles must lie inside the back buffer. During a resize the window can report areas of the
    // new size before the buffers are resized; DXGI rejects those with DXGI_ERROR_INVALID_CALL. Clamp them,
    // and fall back to a full present when nothing valid is left or DXGI still refuses.
    DXGI_SWAP_CHAIN_DESC1 desc{};
    if (FAILED(swapChain1->GetDesc1(&desc)) || desc.Width == 0 || desc.Height == 0) return PresentFull();
    std::vector<RECT> clamped;
    clamped.reserve(count);
    for (UINT32 i = 0; i < count; ++i)
    {
        RECT r = dirtyRectsPx[i];
        r.left = std::max<LONG>(0, r.left); r.top = std::max<LONG>(0, r.top);
        r.right = std::min<LONG>(static_cast<LONG>(desc.Width), r.right); r.bottom = std::min<LONG>(static_cast<LONG>(desc.Height), r.bottom);
        if (r.right > r.left && r.bottom > r.top) clamped.push_back(r);
    }
    if (clamped.empty()) return PresentFull();

    DXGI_PRESENT_PARAMETERS presentParams{};
    presentParams.DirtyRectsCount = static_cast<UINT>(clamped.size());
    presentParams.pDirtyRects = clamped.data();

    auto result = swapChain1->Present1(1, 0, &presentParams);
    if (result == DXGI_ERROR_INVALID_CALL) return PresentFull();
    m_lastDeviceStatus = result;
    return result;
}

} // namespace iui
