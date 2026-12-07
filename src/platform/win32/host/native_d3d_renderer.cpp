// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "native_d3d_renderer.hpp"
#include "iui/platform/win32/native_commands.hpp"
#include "win32_util.hpp"

namespace iui::win32 {

namespace {
constexpr HRESULT kNotImpl = static_cast<HRESULT>(0x80004001);
} // namespace

const NativeD3DRenderer::Procs& NativeD3DRenderer::procs() {
    static const Procs p = [] {
        Procs out;
        out.get_abi_version = NativeLibrary::proc<decltype(out.get_abi_version)>("iUINativeRenderer_GetAbiVersion");
        out.create = NativeLibrary::proc<decltype(out.create)>("iUINativeRenderer_Create");
        out.resize = NativeLibrary::proc<decltype(out.resize)>("iUINativeRenderer_Resize");
        out.render = NativeLibrary::proc<decltype(out.render)>("iUINativeRenderer_Render");
        out.render_dirty = NativeLibrary::proc<decltype(out.render_dirty)>("iUINativeRenderer_RenderDirty");
        out.recover = NativeLibrary::proc<decltype(out.recover)>("iUINativeRenderer_RecoverDevice");
        out.generation = NativeLibrary::proc<decltype(out.generation)>("iUINativeRenderer_GetDeviceGeneration");
        out.destroy = NativeLibrary::proc<decltype(out.destroy)>("iUINativeRenderer_Destroy");
        out.stats = NativeLibrary::proc<decltype(out.stats)>("iUINativeRenderer_GetFrameStats");
        out.image = NativeLibrary::proc<decltype(out.image)>("iUINativeRenderer_RenderToImage");
        out.bgra = NativeLibrary::proc<decltype(out.bgra)>("iUINativeRenderer_RenderToBgra");
        out.surface = NativeLibrary::proc<decltype(out.surface)>("iUINativeRenderer_UpdateRgbaSurface");
        out.surface_ex = NativeLibrary::proc<decltype(out.surface_ex)>("iUINativeRenderer_UpdateRgbaSurfaceEx");
        out.surface_rect = NativeLibrary::proc<decltype(out.surface_rect)>("iUINativeRenderer_UpdateRgbaSurfaceRect");
        out.surface_rect_ex = NativeLibrary::proc<decltype(out.surface_rect_ex)>("iUINativeRenderer_UpdateRgbaSurfaceRectEx");
        out.release_surface = NativeLibrary::proc<decltype(out.release_surface)>("iUINativeRenderer_ReleaseRgbaSurface");
        return out;
    }();
    return p;
}

bool NativeD3DRenderer::try_initialize(HWND hwnd) {
    if (!hwnd) return false;
    const auto& p = procs();
    if (!p.create) return false;
    // Verify ABI version and NativeDrawCommand size when the DLL exports the handshake.
    if (p.get_abi_version) {
        UINT32 abi_version = 0, cmd_size = 0;
        if (FAILED(p.get_abi_version(&abi_version, &cmd_size)) ||
            abi_version != kNativeAbiVersion ||
            cmd_size != static_cast<UINT32>(sizeof(NativeDrawCommand))) {
            return false;
        }
    }
    void* r = nullptr;
    if (FAILED(p.create(hwnd, &r)) || !r) return false;
    renderer_ = r;
    return true;
}

void NativeD3DRenderer::shutdown() {
    if (!renderer_) return;
    if (auto destroy = procs().destroy) destroy(renderer_);
    renderer_ = nullptr;
}

bool NativeD3DRenderer::resize(std::uint32_t w, std::uint32_t h) {
    auto fn = procs().resize;
    return renderer_ && fn && SUCCEEDED(fn(renderer_, w, h));
}

bool NativeD3DRenderer::recover_device() {
    auto fn = procs().recover;
    return renderer_ && fn && SUCCEEDED(fn(renderer_));
}

bool NativeD3DRenderer::render(const std::vector<DrawCommand>& commands, const std::vector<Rect>& dirty_px) {
    const auto& p = procs();
    if (!renderer_ || !p.render) return false;
    ++diag_.frames;
    if (p.generation) diag_.device_generation = p.generation(renderer_);
    if (commands.empty()) return SUCCEEDED(p.render(renderer_, nullptr, 0));

    const NativeCommandBlock block = convert_commands(commands);
    const std::vector<NativeDirtyRect> dirty = to_native_dirty(dirty_px);
    const UINT32 count = static_cast<UINT32>(block.commands.size());
    const bool use_dirty = !dirty.empty() && p.render_dirty != nullptr;

    auto draw = [&]() -> HRESULT {
        return use_dirty ? p.render_dirty(renderer_, block.commands.data(), count, dirty.data(), static_cast<UINT32>(dirty.size()))
                         : p.render(renderer_, block.commands.data(), count);
    };
    HRESULT hr = draw();
    if (use_dirty) { ++diag_.dirty_frames; diag_.dirty_rect_count = static_cast<int>(dirty.size()); } else ++diag_.full_frames;
    diag_.last_status = hr;
    if (hr == kERetry) hr = draw();                                  // native already rebuilt the device: draw again
    if (FAILED(hr) && needs_device_recovery(hr)) {
        ++diag_.recoveries;
        if (recover_device()) {
            hr = draw();
            if (p.generation) diag_.device_generation = p.generation(renderer_);
        } else {
            ++diag_.failures;
        }
    }
    diag_.last_status = hr;
    if (FAILED(hr)) ++diag_.failures;
    return SUCCEEDED(hr);
}

int NativeD3DRenderer::render_to_image(const std::vector<DrawCommand>& commands, std::uint32_t width, std::uint32_t height,
                                       std::uint32_t background_argb, const std::string& path, bool jpeg, float quality, float dpi) {
    auto fn = procs().image;
    if (!renderer_ || !fn) return static_cast<int>(kNotImpl);
    const NativeCommandBlock block = convert_commands(commands);
    const std::wstring wpath = to_wide(path);
    return static_cast<int>(fn(renderer_, block.commands.empty() ? nullptr : block.commands.data(), static_cast<UINT32>(block.commands.size()),
                               width, height, background_argb, wpath.c_str(), jpeg ? 1u : 0u, quality, dpi));
}

int NativeD3DRenderer::render_to_bgra(const std::vector<DrawCommand>& commands, std::uint32_t width, std::uint32_t height,
                                      std::uint32_t background_argb, std::uint8_t* dst_bgra, std::uint32_t dst_stride) {
    auto fn = procs().bgra;
    if (!renderer_ || !fn) return static_cast<int>(kNotImpl);
    const NativeCommandBlock block = convert_commands(commands);
    return static_cast<int>(fn(renderer_, block.commands.empty() ? nullptr : block.commands.data(), static_cast<UINT32>(block.commands.size()),
                               width, height, background_argb, dst_bgra, dst_stride));
}

bool NativeD3DRenderer::update_rgba_surface(std::uint32_t id, std::uint32_t w, std::uint32_t h,
                                            const std::uint8_t* rgba, std::size_t rgba_bytes, std::uint32_t stride) {
    const auto& p = procs();
    std::uint32_t resolved_stride = 0;
    if (!renderer_ || !rgba || !validate_rgba_upload(w, h, rgba_bytes, stride, resolved_stride)) return false;
    if (p.surface_ex) {
        return SUCCEEDED(p.surface_ex(renderer_, id, w, h, rgba, static_cast<UINT64>(rgba_bytes), resolved_stride));
    }
    return p.surface && SUCCEEDED(p.surface(renderer_, id, w, h, rgba, resolved_stride));
}

bool NativeD3DRenderer::update_rgba_surface_rect(std::uint32_t id, std::uint32_t w, std::uint32_t h, std::uint32_t x, std::uint32_t y,
                                                 std::uint32_t rw, std::uint32_t rh,
                                                 const std::uint8_t* rgba, std::size_t rgba_bytes, std::uint32_t stride) {
    const auto& p = procs();
    std::uint32_t resolved_stride = 0;
    if (!renderer_ || !rgba || x > w || y > h || rw > w - x || rh > h - y) return false;
    if (!validate_rgba_upload(rw, rh, rgba_bytes, stride, resolved_stride)) return false;
    if (p.surface_rect_ex) {
        return SUCCEEDED(p.surface_rect_ex(renderer_, id, w, h, x, y, rw, rh, rgba, static_cast<UINT64>(rgba_bytes), resolved_stride));
    }
    return p.surface_rect && SUCCEEDED(p.surface_rect(renderer_, id, w, h, x, y, rw, rh, rgba, resolved_stride));
}

void NativeD3DRenderer::release_rgba_surface(std::uint32_t id) {
    if (auto fn = procs().release_surface; fn && renderer_) fn(renderer_, id);
}

bool NativeD3DRenderer::frame_stats(std::uint64_t& frames, std::uint64_t& full, std::uint64_t& partial) {
    auto fn = procs().stats;
    UINT64 f = 0, a = 0, p = 0;
    if (!renderer_ || !fn || FAILED(fn(renderer_, &f, &a, &p))) return false;
    frames = f; full = a; partial = p;
    return true;
}

} // namespace iui::win32
