// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// The Win32 window host (Windows-only). Owns the HWND, window class and procedure, the native renderer, the message loop,
// and the translation of mouse / keyboard / pen / IME / file-drop / DPI / activation messages into iui::Window::process_*
// and notify_* calls. Framework behaviour (layout, input routing, popups, dialog results) stays in iui::Window.
#pragma once
#include <windows.h>
#include <shellapi.h>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include "iui/core/input/routing/input.hpp"
#include "iui/core/window/window.hpp"

namespace iui::win32 {

class NativeD3DRenderer;

class Win32WindowHost final : public IWindowHost {
public:
    Win32WindowHost();
    ~Win32WindowHost() override;

    // ---- IWindowHost
    void attach(Window& window) override { window_ = &window; }
    std::intptr_t native_handle() const override { return reinterpret_cast<std::intptr_t>(hwnd_); }
    bool is_created() const override { return hwnd_ != nullptr; }
    IRenderBackend* renderer() override;
    PixelRect screen_bounds() const override;
    void show() override;
    void destroy() override;
    void before_destroy() override;
    int run_message_loop() override;
    void show_modal(Window& owner) override;
    void set_title(const std::string& title) override;
    void invalidate() override;
    void invalidate(const Rect& dip_bounds) override;
    void set_pointer_capture(bool captured) override;
    void refresh_cursor() override;
    Point cursor_position() override;
    std::pair<int, int> point_to_screen(Point dips) override;
    void begin_system_move() override;
    void set_accepts_files(bool accepts) override;
    bool try_get_placement(PixelRect& normal_bounds, bool& maximized) override;

    // ---- Windows specifics
    /// Raw window messages, before iUI handles them. Return true (and set `result`) to stop iUI's handling.
    using MessageHook = std::function<bool(UINT msg, WPARAM wparam, LPARAM lparam, LRESULT& result)>;
    MessageHook message_hook;
    HWND hwnd() const { return hwnd_; }
    /// Opts the process into per-monitor DPI awareness (call before the first window; Win32Platform::use() does).
    static void ensure_dpi_awareness();
    /// Icon (.ico) for title bars and taskbar buttons. When empty, the program's embedded icon (resource id 1) is used.
    static std::wstring icon_file;

private:
    static LRESULT CALLBACK static_wnd_proc(HWND, UINT, WPARAM, LPARAM);
    LRESULT wnd_proc(HWND, UINT, WPARAM, LPARAM);
    static void ensure_class();
    static bool is_input_message(UINT msg);

    // lifecycle and layout
    void on_destroy(HWND hwnd);
    void on_size(int width_px, int height_px);
    void on_dpi_changed(WPARAM wp, LPARAM lp);
    void on_tick();
    void update_click_settings();
    float window_scale() const;
    void paint();
    void paint_gdi_fallback(HDC hdc, const DisplayList& list);
    std::vector<Rect> read_update_region();

    // input translation
    KeyEventArgs key_args(WPARAM wp, LPARAM lp, bool system) const;
    PointerEventArgs mouse_args(WPARAM wp, int x, int y, PointerButton button) const;
    std::string read_composition(HWND hwnd) const;
    void on_mouse_move(WPARAM wp, LPARAM lp);
    void on_mouse_button(WPARAM wp, LPARAM lp, PointerButton button, bool down);
    void on_mouse_wheel(WPARAM wp, LPARAM lp, bool horizontal);
    bool try_handle_pen(UINT msg, WPARAM wp);
    void on_drop_files(HDROP drop);
    void apply_cursor();
    void apply_file_drop(bool accept);

    Window* window_ = nullptr;
    HWND hwnd_ = nullptr;
    std::unique_ptr<NativeD3DRenderer> renderer_;
    TextInputAssembler text_assembler_;
    bool tracking_leave_ = false, pointer_inside_ = false, releasing_capture_ = false, destroying_ = false;
    int swallow_sys_key_up_ = 0;
    int last_move_x_ = -1, last_move_y_ = -1;
    unsigned last_move_buttons_ = 0;
    PointerButton pen_button_ = PointerButton::None;
    long long last_tick_counter_ = 0;
    double counter_frequency_ = 1;
};

} // namespace iui::win32
