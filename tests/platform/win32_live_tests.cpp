// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// Live Windows integration test: loads iUI.Native.dll beside this executable, verifies the C ABI
// version/struct-size handshake, creates a real Win32 HWND + D3D11/Direct2D NativeD3DRenderer,
// validates RGBA surface uploads (including H1 bounds rejection), renders DrawCommands, and exports a PNG.
#include "check.hpp"

#include <cstdio>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

#include "iui/core/controls/basic/basic.hpp"
#include "iui/core/layout/panels/panels.hpp"
#include "iui/core/rendering/drawing/drawing.hpp"
#include "iui/core/window/window.hpp"
#include "iui/platform/win32/native_commands.hpp"
#include "iui/platform/win32/host/win32_platform.hpp"
#include "iui/platform/win32/host/win32_window_host.hpp"
#include "native_d3d_renderer.hpp"
#include "win32_util.hpp"

using namespace iui;
using namespace iui::win32;

namespace {

void test_native_dll_loaded_and_abi_handshake() {
    HMODULE mod = NativeLibrary::module();
    CHECK(mod != nullptr, "iUI.Native.dll loads from executable directory");

    using GetAbiFn = HRESULT(__stdcall*)(UINT32*, UINT32*);
    auto get_abi = NativeLibrary::proc<GetAbiFn>("iUINativeRenderer_GetAbiVersion");
    CHECK(get_abi != nullptr, "iUINativeRenderer_GetAbiVersion exported");
    if (!get_abi) return;

    UINT32 ver = 0, cmd_size = 0;
    CHECK(SUCCEEDED(get_abi(&ver, &cmd_size)), "GetAbiVersion succeeds");
    CHECK_EQ(ver, kNativeAbiVersion, "ABI version matches kNativeAbiVersion");
    CHECK_EQ(cmd_size, static_cast<UINT32>(sizeof(NativeDrawCommand)), "NativeDrawCommand size matches");

    // Null-pointer safety (H2/H1 contract)
    CHECK(FAILED(get_abi(nullptr, &cmd_size)), "GetAbiVersion rejects null version ptr");
    CHECK(FAILED(get_abi(&ver, nullptr)), "GetAbiVersion rejects null size ptr");
}

void test_live_hwnd_d3d_renderer_and_rgba_upload() {
    HWND hwnd = CreateWindowExW(
        0, L"STATIC", L"iUI Live Smoke", WS_POPUP,
        0, 0, 320, 200, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    CHECK(hwnd != nullptr, "CreateWindowExW creates test HWND");
    if (!hwnd) return;

    NativeD3DRenderer renderer;
    const bool inited = renderer.try_initialize(hwnd);
    CHECK(inited, "NativeD3DRenderer initializes against real HWND");
    if (inited) {
        CHECK(renderer.is_available(), "renderer reports available");
        CHECK(renderer.resize(320, 200), "renderer resize succeeds");

        // H1 bounds-checked RGBA surface upload: valid 8x8 RGBA buffer succeeds.
        std::vector<std::uint8_t> pixels(8 * 8 * 4, 0xFF);
        for (std::size_t i = 0; i < pixels.size(); i += 4) {
            pixels[i + 0] = 0x22;
            pixels[i + 1] = 0x66;
            pixels[i + 2] = 0xCC;
            pixels[i + 3] = 0xFF;
        }
        CHECK(renderer.update_rgba_surface(42, 8, 8, pixels.data(), pixels.size(), 8 * 4),
              "update_rgba_surface succeeds for valid buffer");
        CHECK(renderer.update_rgba_surface_rect(42, 8, 8, 2, 2, 4, 4, pixels.data(), 4 * 4 * 4, 4 * 4),
              "update_rgba_surface_rect succeeds for valid sub-rect");

        // H1 rejection: truncated buffer or invalid stride MUST be rejected without crashing.
        CHECK(!renderer.update_rgba_surface(42, 8, 8, pixels.data(), 16, 8 * 4),
              "update_rgba_surface rejects short buffer");
        CHECK(!renderer.update_rgba_surface(42, 8, 8, pixels.data(), pixels.size(), 4),
              "update_rgba_surface rejects stride < width*4");
        CHECK(!renderer.update_rgba_surface_rect(42, 8, 8, 6, 6, 4, 4, pixels.data(), pixels.size(), 4 * 4),
              "update_rgba_surface_rect rejects out-of-bounds rect");
        CHECK(!renderer.update_rgba_surface_rect(42, 8, 8, 0, 0, 4, 4, pixels.data(), 8, 4 * 4),
              "update_rgba_surface_rect rejects short buffer");

        // Build and render a real DisplayList with FillRect, Text, and RgbaSurface.
        DisplayList list;
        DrawingContext dc(list);
        dc.fill_rect({0, 0, 320, 200}, 0xFFF8F9FBu);
        dc.fill_rect({12, 12, 296, 36}, 0xFF185ABDu, 1.f, 4.f);
        dc.text({20, 18, 280, 24}, "iUI Live Direct2D Smoke Test", 0xFFFFFFFFu, 14.f, 400.f, "Segoe UI");
        dc.draw_rgba_surface({20, 64, 64, 64}, 42);

        CHECK(renderer.render(list.commands(), {}), "Direct2D frame render succeeds");
        CHECK_EQ(renderer.diagnostics().frames, 1, "frame counter incremented");
        CHECK_EQ(renderer.diagnostics().failures, 0, "zero render failures");

        // Export to a temporary PNG and verify the PNG header bytes.
        wchar_t tmp_dir[MAX_PATH]{};
        GetTempPathW(MAX_PATH, tmp_dir);
        std::string png_path = to_utf8(tmp_dir) + "iui_live_smoke_test.png";
        const int hr = renderer.render_to_image(list.commands(), 320, 200, 0xFFF8F9FBu, png_path, false, 0.9f, 96.f);
        CHECK(hr >= 0, "render_to_image PNG export succeeds");
        {
            std::ifstream f(png_path, std::ios::binary);
            unsigned char sig[8]{};
            f.read(reinterpret_cast<char*>(sig), 8);
            CHECK(f.gcount() == 8, "exported PNG is readable");
            CHECK_EQ(sig[0], 0x89u, "PNG magic byte 0");
            CHECK_EQ(sig[1], static_cast<unsigned char>('P'), "PNG magic byte 1");
            CHECK_EQ(sig[2], static_cast<unsigned char>('N'), "PNG magic byte 2");
            CHECK_EQ(sig[3], static_cast<unsigned char>('G'), "PNG magic byte 3");
        }
        std::remove(png_path.c_str());

        renderer.release_rgba_surface(42);
        renderer.shutdown();
    }

    DestroyWindow(hwnd);
}

void test_win32_platform_window_and_display_list() {
    Win32Platform::use();
    Window win("iUI Live Window", 400, 260);
    auto root = std::make_unique<StackPanel>(StackPanel::Orientation::Vertical, 4.f);
    auto btn = std::make_unique<Button>("OK");
    root->add_child(std::move(btn));
    win.set_content(std::move(root));
    CHECK(win.content() != nullptr, "Window content attached");
    win.update_layout();
    auto dl = win.build_display_list();
    CHECK(!dl.empty(), "Window builds non-empty DisplayList");
}

} // namespace

int main() {
    test_native_dll_loaded_and_abi_handshake();
    test_live_hwnd_d3d_renderer_and_rgba_upload();
    test_win32_platform_window_and_display_list();
    return finish("win32_live");
}
