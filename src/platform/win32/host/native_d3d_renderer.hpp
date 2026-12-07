// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// IRenderBackend over the native Direct2D renderer (iUI.Native.dll), called through its flat C ABI.
#pragma once
#include <windows.h>
#include "iui/core/platform/platform.hpp"
#include "iui/platform/win32/native_commands.hpp"

namespace iui::win32 {

class NativeD3DRenderer final : public IRenderBackend {
public:
    NativeD3DRenderer() = default;
    ~NativeD3DRenderer() override { shutdown(); }
    NativeD3DRenderer(const NativeD3DRenderer&) = delete;
    NativeD3DRenderer& operator=(const NativeD3DRenderer&) = delete;

    /// Creates the swap chain and device for the window. False when the DLL, exports, or ABI check fail.
    bool try_initialize(HWND hwnd);
    void shutdown();

    bool is_available() const override { return renderer_ != nullptr; }
    const RenderDiagnostics& diagnostics() const override { return diag_; }
    bool resize(std::uint32_t width_px, std::uint32_t height_px) override;
    bool render(const std::vector<DrawCommand>& commands, const std::vector<Rect>& dirty_px) override;
    int render_to_image(const std::vector<DrawCommand>& commands, std::uint32_t width, std::uint32_t height, std::uint32_t background_argb,
                        const std::string& path, bool jpeg, float quality, float dpi) override;
    int render_to_bgra(const std::vector<DrawCommand>& commands, std::uint32_t width, std::uint32_t height, std::uint32_t background_argb,
                       std::uint8_t* dst_bgra, std::uint32_t dst_stride) override;
    bool update_rgba_surface(std::uint32_t id, std::uint32_t width, std::uint32_t height,
                             const std::uint8_t* rgba, std::size_t rgba_bytes, std::uint32_t stride = 0) override;
    bool update_rgba_surface_rect(std::uint32_t id, std::uint32_t width, std::uint32_t height, std::uint32_t x, std::uint32_t y,
                                  std::uint32_t rect_width, std::uint32_t rect_height,
                                  const std::uint8_t* rgba, std::size_t rgba_bytes, std::uint32_t stride = 0) override;
    void release_rgba_surface(std::uint32_t id) override;
    /// Native frame counters: total frames, full redraws, dirty-rect-only redraws.
    bool frame_stats(std::uint64_t& frames, std::uint64_t& full, std::uint64_t& partial);

private:
    struct Procs {
        HRESULT(__stdcall* get_abi_version)(UINT32*, UINT32*) = nullptr;
        HRESULT(__stdcall* create)(HWND, void**) = nullptr;
        HRESULT(__stdcall* resize)(void*, UINT32, UINT32) = nullptr;
        HRESULT(__stdcall* render)(void*, const NativeDrawCommand*, UINT32) = nullptr;
        HRESULT(__stdcall* render_dirty)(void*, const NativeDrawCommand*, UINT32, const NativeDirtyRect*, UINT32) = nullptr;
        HRESULT(__stdcall* recover)(void*) = nullptr;
        UINT64(__stdcall* generation)(void*) = nullptr;
        void(__stdcall* destroy)(void*) = nullptr;
        HRESULT(__stdcall* stats)(void*, UINT64*, UINT64*, UINT64*) = nullptr;
        HRESULT(__stdcall* image)(void*, const NativeDrawCommand*, UINT32, UINT32, UINT32, UINT32, const wchar_t*, UINT32, float, float) = nullptr;
        HRESULT(__stdcall* bgra)(void*, const NativeDrawCommand*, UINT32, UINT32, UINT32, UINT32, UINT8*, UINT32) = nullptr;
        HRESULT(__stdcall* surface)(void*, UINT32, UINT32, UINT32, const UINT8*, UINT32) = nullptr;
        HRESULT(__stdcall* surface_ex)(void*, UINT32, UINT32, UINT32, const UINT8*, UINT64, UINT32) = nullptr;
        HRESULT(__stdcall* surface_rect)(void*, UINT32, UINT32, UINT32, UINT32, UINT32, UINT32, UINT32, const UINT8*, UINT32) = nullptr;
        HRESULT(__stdcall* surface_rect_ex)(void*, UINT32, UINT32, UINT32, UINT32, UINT32, UINT32, UINT32, const UINT8*, UINT64, UINT32) = nullptr;
        void(__stdcall* release_surface)(void*, UINT32) = nullptr;
    };

    static const Procs& procs();
    bool recover_device();
    void* renderer_ = nullptr;
    RenderDiagnostics diag_;
};

} // namespace iui::win32
