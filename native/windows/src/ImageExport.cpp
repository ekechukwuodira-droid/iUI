// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// ImageExport.cpp
// Renders a command list into an off-screen bitmap and writes it as PNG or JPEG (WIC). The same drawing code
// as the screen is used (SceneGraph::DrawCommandList), so an export looks exactly like the canvas.
// Commands are in pixels of the output image (the caller scales document units to pixels).

#include "SceneGraph.h"
#include <wincodec.h>
#include <cstring>
#include <vector>

namespace iui {

namespace {

HRESULT WriteImage(const BYTE* pixels, UINT32 stride, UINT32 w, UINT32 h, const wchar_t* path, UINT32 format, float quality, float dpi)
{
    ComPtr<IWICImagingFactory> wic;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(wic.GetAddressOf()));
    if (FAILED(hr)) return hr;
    // Premultiplied BGRA from Direct2D; PNG gets straight alpha, JPEG opaque BGR.
    ComPtr<IWICBitmap> bitmap;
    hr = wic->CreateBitmapFromMemory(w, h, GUID_WICPixelFormat32bppPBGRA, stride, stride * h, const_cast<BYTE*>(pixels), bitmap.GetAddressOf());
    if (FAILED(hr)) return hr;
    WICPixelFormatGUID target = format == 1 ? GUID_WICPixelFormat24bppBGR : GUID_WICPixelFormat32bppBGRA;
    ComPtr<IWICFormatConverter> converter;
    hr = wic->CreateFormatConverter(converter.GetAddressOf());
    if (FAILED(hr)) return hr;
    hr = converter->Initialize(bitmap.Get(), target, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom);
    if (FAILED(hr)) return hr;

    ComPtr<IWICStream> stream;
    hr = wic->CreateStream(stream.GetAddressOf());
    if (FAILED(hr)) return hr;
    hr = stream->InitializeFromFilename(path, GENERIC_WRITE);
    if (FAILED(hr)) return hr;
    ComPtr<IWICBitmapEncoder> encoder;
    hr = wic->CreateEncoder(format == 1 ? GUID_ContainerFormatJpeg : GUID_ContainerFormatPng, nullptr, encoder.GetAddressOf());
    if (FAILED(hr)) return hr;
    hr = encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache);
    if (FAILED(hr)) return hr;
    ComPtr<IWICBitmapFrameEncode> frame;
    ComPtr<IPropertyBag2> props;
    hr = encoder->CreateNewFrame(frame.GetAddressOf(), props.GetAddressOf());
    if (FAILED(hr)) return hr;
    if (format == 1 && props) {
        PROPBAG2 option{}; option.pstrName = const_cast<LPOLESTR>(L"ImageQuality");
        VARIANT value; VariantInit(&value); value.vt = VT_R4; value.fltVal = quality < 0.05f ? 0.05f : (quality > 1.f ? 1.f : quality);
        props->Write(1, &option, &value);
    }
    hr = frame->Initialize(props.Get());
    if (FAILED(hr)) return hr;
    hr = frame->SetSize(w, h);
    if (FAILED(hr)) return hr;
    if (dpi > 0) frame->SetResolution(dpi, dpi);
    WICPixelFormatGUID fmt = target;
    hr = frame->SetPixelFormat(&fmt);
    if (FAILED(hr)) return hr;
    hr = frame->WriteSource(converter.Get(), nullptr);
    if (FAILED(hr)) return hr;
    hr = frame->Commit();
    if (FAILED(hr)) return hr;
    return encoder->Commit();
}

} // namespace

HRESULT SceneGraph::RenderCommandsToImage(const NativeDrawCommand* commands, UINT32 count, UINT32 width, UINT32 height,
                                          UINT32 backgroundArgb, const wchar_t* path, UINT32 format, float quality, float dpi)
{
    if ((!commands && count) || !path || width == 0 || height == 0) return E_INVALIDARG;
    auto d2d = m_d3d.D2DContext();
    if (!d2d) return E_FAIL;
    std::lock_guard<std::mutex> l(m_mutex);
    if (width > d2d->GetMaximumBitmapSize() || height > d2d->GetMaximumBitmapSize()) return static_cast<HRESULT>(0x8000000BL); // E_BOUNDS: larger than the GPU's maximum bitmap size

    // Off-screen target at 96 dpi, so one command unit is one output pixel.
    const auto pf = D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED);
    ComPtr<ID2D1Bitmap1> target, readback;
    HRESULT hr = d2d->CreateBitmap(D2D1::SizeU(width, height), nullptr, 0,
        D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET, pf, 96.f, 96.f), target.GetAddressOf());
    if (FAILED(hr)) return hr;
    hr = d2d->CreateBitmap(D2D1::SizeU(width, height), nullptr, 0,
        D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, pf, 96.f, 96.f), readback.GetAddressOf());
    if (FAILED(hr)) return hr;

    ComPtr<ID2D1Image> previous;
    d2d->GetTarget(previous.GetAddressOf());
    float oldDpiX = 96.f, oldDpiY = 96.f;
    d2d->GetDpi(&oldDpiX, &oldDpiY);
    D2D1_MATRIX_3X2_F oldTransform;
    d2d->GetTransform(&oldTransform);

    d2d->SetTarget(target.Get());
    d2d->SetDpi(96.f, 96.f);
    d2d->BeginDraw();
    d2d->SetTransform(D2D1::Matrix3x2F::Identity());
    const float a = ((backgroundArgb >> 24) & 255) / 255.f;
    d2d->Clear(D2D1::ColorF(((backgroundArgb >> 16) & 255) / 255.f, ((backgroundArgb >> 8) & 255) / 255.f, (backgroundArgb & 255) / 255.f, a));
    hr = DrawCommandList(commands, count);
    HRESULT end = d2d->EndDraw();

    // Put the window's drawing state back before anything else.
    d2d->SetTarget(previous.Get());
    d2d->SetDpi(oldDpiX, oldDpiY);
    d2d->SetTransform(oldTransform);
    if (FAILED(hr)) return hr;
    if (FAILED(end)) return end;

    D2D1_POINT_2U origin{0, 0};
    D2D1_RECT_U all{0, 0, width, height};
    hr = readback->CopyFromBitmap(&origin, target.Get(), &all);
    if (FAILED(hr)) return hr;
    D2D1_MAPPED_RECT mapped{};
    hr = readback->Map(D2D1_MAP_OPTIONS_READ, &mapped);
    if (FAILED(hr)) return hr;
    hr = WriteImage(mapped.bits, mapped.pitch, width, height, path, format, quality, dpi);
    readback->Unmap();
    return hr;
}

HRESULT SceneGraph::RenderCommandsToBgra(const NativeDrawCommand* commands, UINT32 count, UINT32 width, UINT32 height,
                                         UINT32 backgroundArgb, uint8_t* dstBgra, UINT32 dstStride)
{
    if ((!commands && count) || !dstBgra || width == 0 || height == 0 || dstStride < width * 4) return E_INVALIDARG;
    auto d2d = m_d3d.D2DContext();
    if (!d2d) return E_FAIL;
    std::lock_guard<std::mutex> l(m_mutex);
    if (width > d2d->GetMaximumBitmapSize() || height > d2d->GetMaximumBitmapSize()) return static_cast<HRESULT>(0x8000000BL);

    const uint64_t gen = m_d3d.DeviceGeneration();
    if (!m_exportTarget || !m_exportReadback || m_exportW != width || m_exportH != height || m_exportGen != gen) {
        m_exportTarget.Reset();
        m_exportReadback.Reset();
        const auto pf = D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED);
        HRESULT hr = d2d->CreateBitmap(D2D1::SizeU(width, height), nullptr, 0,
            D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET, pf, 96.f, 96.f), m_exportTarget.GetAddressOf());
        if (FAILED(hr)) return hr;
        hr = d2d->CreateBitmap(D2D1::SizeU(width, height), nullptr, 0,
            D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, pf, 96.f, 96.f), m_exportReadback.GetAddressOf());
        if (FAILED(hr)) { m_exportTarget.Reset(); return hr; }
        m_exportW = width;
        m_exportH = height;
        m_exportGen = gen;
    }

    ComPtr<ID2D1Image> previous;
    d2d->GetTarget(previous.GetAddressOf());
    float oldDpiX = 96.f, oldDpiY = 96.f;
    d2d->GetDpi(&oldDpiX, &oldDpiY);
    D2D1_MATRIX_3X2_F oldTransform;
    d2d->GetTransform(&oldTransform);

    d2d->SetTarget(m_exportTarget.Get());
    d2d->SetDpi(96.f, 96.f);
    d2d->BeginDraw();
    d2d->SetTransform(D2D1::Matrix3x2F::Identity());
    const float a = ((backgroundArgb >> 24) & 255) / 255.f;
    d2d->Clear(D2D1::ColorF(((backgroundArgb >> 16) & 255) / 255.f, ((backgroundArgb >> 8) & 255) / 255.f, (backgroundArgb & 255) / 255.f, a));
    HRESULT hr = DrawCommandList(commands, count);
    HRESULT end = d2d->EndDraw();

    d2d->SetTarget(previous.Get());
    d2d->SetDpi(oldDpiX, oldDpiY);
    d2d->SetTransform(oldTransform);
    if (FAILED(hr)) return hr;
    if (FAILED(end)) return end;

    D2D1_POINT_2U origin{0, 0};
    D2D1_RECT_U all{0, 0, width, height};
    hr = m_exportReadback->CopyFromBitmap(&origin, m_exportTarget.Get(), &all);
    if (FAILED(hr)) return hr;
    D2D1_MAPPED_RECT mapped{};
    hr = m_exportReadback->Map(D2D1_MAP_OPTIONS_READ, &mapped);
    if (FAILED(hr)) return hr;
    const UINT32 rowBytes = width * 4;
    for (UINT32 y = 0; y < height; ++y) {
        std::memcpy(dstBgra + static_cast<std::size_t>(y) * dstStride,
                    mapped.bits + static_cast<std::size_t>(y) * mapped.pitch,
                    rowBytes);
    }
    m_exportReadback->Unmap();
    return S_OK;
}

} // namespace iui
