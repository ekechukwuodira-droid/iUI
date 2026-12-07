// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "SceneGraph.h"
#include <limits>
#include <new>

using namespace iui;

namespace {
constexpr UINT32 kNativeAbiVersion = 1;

template <class Fn>
HRESULT AbiGuard(Fn&& fn) noexcept {
    try {
        return fn();
    } catch (const std::bad_alloc&) {
        return E_OUTOFMEMORY;
    } catch (...) {
        return E_FAIL;
    }
}
} // namespace

extern "C" __declspec(dllexport) HRESULT __stdcall
iUINativeRenderer_GetAbiVersion(UINT32* version, UINT32* commandSize)
{
    if (!version || !commandSize) return E_POINTER;
    *version = kNativeAbiVersion;
    *commandSize = static_cast<UINT32>(sizeof(NativeDrawCommand));
    return S_OK;
}

extern "C" __declspec(dllexport) HRESULT __stdcall
iUICreateSceneGraph(ISceneGraph** ppGraph)
{
    return AbiGuard([&]() -> HRESULT {
        if (ppGraph == nullptr) return E_POINTER;
        *ppGraph = nullptr;
        SceneGraph* g = new (std::nothrow) SceneGraph();
        if (!g) return E_OUTOFMEMORY;
        *ppGraph = g;
        return S_OK;
    });
}

extern "C" __declspec(dllexport) HRESULT __stdcall
iUINativeRenderer_Create(HWND hwnd, void** ppRenderer)
{
    return AbiGuard([&]() -> HRESULT {
        if (!ppRenderer) return E_POINTER;
        *ppRenderer = nullptr;
        ISceneGraph* graph = nullptr;
        (void)CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); // S_FALSE/RPC_E_CHANGED_MODE are acceptable here
        HRESULT hr = iUICreateSceneGraph(&graph);
        if (FAILED(hr)) return hr;
        hr = graph->Initialize(hwnd);
        if (FAILED(hr)) { graph->Release(); return hr; }
        *ppRenderer = graph;
        return S_OK;
    });
}

extern "C" __declspec(dllexport) HRESULT __stdcall
iUINativeRenderer_Resize(void* renderer, UINT32 width, UINT32 height)
{
    return AbiGuard([&]() -> HRESULT {
        if (!renderer) return E_POINTER;
        return static_cast<ISceneGraph*>(renderer)->Resize(width, height);
    });
}

extern "C" __declspec(dllexport) HRESULT __stdcall
iUINativeRenderer_Render(void* renderer, const NativeDrawCommand* commands, UINT32 count)
{
    return AbiGuard([&]() -> HRESULT {
        if (!renderer) return E_POINTER;
        if (count && !commands) return E_POINTER;
        return static_cast<SceneGraph*>(static_cast<ISceneGraph*>(renderer))->RenderNativeCommands(commands, count, nullptr, 0);
    });
}

extern "C" __declspec(dllexport) HRESULT __stdcall
iUINativeRenderer_RenderDirty(void* renderer, const NativeDrawCommand* commands, UINT32 count, const RECT* dirtyRects, UINT32 dirtyCount)
{
    return AbiGuard([&]() -> HRESULT {
        if (!renderer) return E_POINTER;
        if ((count && !commands) || (dirtyCount && !dirtyRects)) return E_POINTER;
        return static_cast<SceneGraph*>(static_cast<ISceneGraph*>(renderer))->RenderNativeCommands(commands, count, dirtyRects, dirtyCount);
    });
}

extern "C" __declspec(dllexport) HRESULT __stdcall
iUINativeRenderer_RecoverDevice(void* renderer)
{
    return AbiGuard([&]() -> HRESULT {
        if (!renderer) return E_POINTER;
        return static_cast<SceneGraph*>(static_cast<ISceneGraph*>(renderer))->RecoverDevice();
    });
}

extern "C" __declspec(dllexport) UINT64 __stdcall
iUINativeRenderer_GetDeviceGeneration(void* renderer)
{
    try {
        if (!renderer) return 0;
        return static_cast<SceneGraph*>(static_cast<ISceneGraph*>(renderer))->DeviceGeneration();
    } catch (...) {
        return 0;
    }
}

extern "C" __declspec(dllexport) void __stdcall
iUINativeRenderer_Destroy(void* renderer)
{
    try {
        if (renderer) static_cast<ISceneGraph*>(renderer)->Release();
    } catch (...) {}
}

extern "C" __declspec(dllexport) HRESULT __stdcall
iUINativeRenderer_GetFrameStats(void* renderer, UINT64* frames, UINT64* fullFrames, UINT64* partialFrames)
{
    return AbiGuard([&]() -> HRESULT {
        if (!renderer) return E_POINTER;
        static_cast<SceneGraph*>(static_cast<ISceneGraph*>(renderer))->FrameStats(frames, fullFrames, partialFrames);
        return S_OK;
    });
}

// Image export: renders commands (in output pixels) off-screen with this renderer's device and writes the file.
// format 0 = PNG (keeps transparency), 1 = JPEG (quality 0..1). dpi is recorded in the file.
extern "C" __declspec(dllexport) HRESULT __stdcall
iUINativeRenderer_RenderToImage(void* renderer, const NativeDrawCommand* commands, UINT32 count, UINT32 width, UINT32 height,
                                UINT32 backgroundArgb, const wchar_t* path, UINT32 format, float quality, float dpi)
{
    return AbiGuard([&]() -> HRESULT {
        if (!renderer) return E_POINTER;
        if (count && !commands) return E_POINTER;
        return static_cast<SceneGraph*>(static_cast<ISceneGraph*>(renderer))->RenderCommandsToImage(commands, count, width, height, backgroundArgb, path, format, quality, dpi);
    });
}

extern "C" __declspec(dllexport) HRESULT __stdcall
iUINativeRenderer_RenderToBgra(void* renderer, const NativeDrawCommand* commands, UINT32 count, UINT32 width, UINT32 height,
                               UINT32 backgroundArgb, uint8_t* dstBgra, UINT32 dstStride)
{
    return AbiGuard([&]() -> HRESULT {
        if (!renderer) return E_POINTER;
        if (count && !commands) return E_POINTER;
        return static_cast<SceneGraph*>(static_cast<ISceneGraph*>(renderer))->RenderCommandsToBgra(commands, count, width, height, backgroundArgb, dstBgra, dstStride);
    });
}

extern "C" __declspec(dllexport) HRESULT __stdcall
iUINativeRenderer_UpdateRgbaSurfaceEx(void* renderer, UINT32 surfaceId, UINT32 width, UINT32 height,
                                      const uint8_t* rgba, UINT64 bufferBytes, UINT32 stride)
{
    return AbiGuard([&]() -> HRESULT {
        if (!renderer || !rgba) return E_POINTER;
        return static_cast<SceneGraph*>(static_cast<ISceneGraph*>(renderer))->UpdateRgbaSurface(surfaceId, width, height, rgba, bufferBytes, stride);
    });
}

extern "C" __declspec(dllexport) HRESULT __stdcall
iUINativeRenderer_UpdateRgbaSurfaceRectEx(void* renderer, UINT32 surfaceId, UINT32 width, UINT32 height, UINT32 x, UINT32 y,
                                          UINT32 rectWidth, UINT32 rectHeight, const uint8_t* rgba, UINT64 bufferBytes, UINT32 stride)
{
    return AbiGuard([&]() -> HRESULT {
        if (!renderer || !rgba) return E_POINTER;
        return static_cast<SceneGraph*>(static_cast<ISceneGraph*>(renderer))->UpdateRgbaSurfaceRect(surfaceId, width, height, x, y, rectWidth, rectHeight, rgba, bufferBytes, stride);
    });
}

// Legacy exports kept for ABI compatibility; still validate stride >= width * 4 and catch all exceptions.
extern "C" __declspec(dllexport) HRESULT __stdcall
iUINativeRenderer_UpdateRgbaSurface(void* renderer, UINT32 surfaceId, UINT32 width, UINT32 height, const uint8_t* rgba, UINT32 stride)
{
    return iUINativeRenderer_UpdateRgbaSurfaceEx(renderer, surfaceId, width, height, rgba, (std::numeric_limits<UINT64>::max)(), stride);
}

extern "C" __declspec(dllexport) HRESULT __stdcall
iUINativeRenderer_UpdateRgbaSurfaceRect(void* renderer, UINT32 surfaceId, UINT32 width, UINT32 height, UINT32 x, UINT32 y,
                                        UINT32 rectWidth, UINT32 rectHeight, const uint8_t* rgba, UINT32 stride)
{
    return iUINativeRenderer_UpdateRgbaSurfaceRectEx(renderer, surfaceId, width, height, x, y, rectWidth, rectHeight, rgba, (std::numeric_limits<UINT64>::max)(), stride);
}

extern "C" __declspec(dllexport) void __stdcall
iUINativeRenderer_ReleaseRgbaSurface(void* renderer, UINT32 surfaceId)
{
    try {
        if (renderer) static_cast<SceneGraph*>(static_cast<ISceneGraph*>(renderer))->ReleaseRgbaSurface(surfaceId);
    } catch (...) {}
}
