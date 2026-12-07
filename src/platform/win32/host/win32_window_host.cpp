// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include <cstring>
#include <memory>
#include <vector>
#include "iui/core/input/cursor/cursor.hpp"
#include "iui/platform/win32/host/win32_window_host.hpp"
#include <algorithm>
#include <cmath>
#include <mutex>
#include "iui/platform/win32/native_commands.hpp"
#include "iui/platform/win32/translator.hpp"
#include "iui/platform/win32/window_styles.hpp"
#include "native_d3d_renderer.hpp"
#include "win32_util.hpp"

namespace iui::win32 {

namespace {
constexpr wchar_t kClassName[] = L"iUIWindow";
constexpr UINT WM_APP_INVOKE = 0x8007;           // dispatcher wake-up (WM_APP + 7)
constexpr UINT_PTR kTickTimer = 1;
constexpr UINT kTickMilliseconds = 16;

std::mutex g_registry_mutex;
std::unordered_map<HWND, Win32WindowHost*>& registry() { static std::unordered_map<HWND, Win32WindowHost*> r; return r; }
bool g_class_registered = false;

bool key_down(int vk) { return (GetKeyState(vk) & 0x8000) != 0; }

HICON load_app_icon(bool small_icon) {
    const int w = GetSystemMetrics(small_icon ? SM_CXSMICON : SM_CXICON), h = GetSystemMetrics(small_icon ? SM_CYSMICON : SM_CYICON);
    if (!Win32WindowHost::icon_file.empty()) {
        if (HANDLE h2 = LoadImageW(nullptr, Win32WindowHost::icon_file.c_str(), IMAGE_ICON, w, h, LR_LOADFROMFILE)) return static_cast<HICON>(h2);
    }
    if (HANDLE embedded = LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON, w, h, 0)) return static_cast<HICON>(embedded);
    return LoadIconW(nullptr, IDI_APPLICATION);
}
} // namespace

std::wstring Win32WindowHost::icon_file;

Win32WindowHost::Win32WindowHost() : renderer_(std::make_unique<NativeD3DRenderer>()) {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    counter_frequency_ = static_cast<double>(f.QuadPart);
}

Win32WindowHost::~Win32WindowHost() {
    if (hwnd_) {
        // The window is going away without a WM_DESTROY round trip: detach so late messages cannot reach a dead host.
        SetWindowLongPtrW(hwnd_, GWLP_USERDATA, 0);
        { std::lock_guard<std::mutex> l(g_registry_mutex); registry().erase(hwnd_); }
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
}

IRenderBackend* Win32WindowHost::renderer() { return renderer_.get(); }

void Win32WindowHost::ensure_dpi_awareness() {
    static bool done = false;
    if (done) return;
    done = true;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
}

void Win32WindowHost::ensure_class() {
    if (g_class_registered) return;
    ensure_dpi_awareness();
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof wc;
    wc.style = CS_HREDRAW | CS_VREDRAW;          // no CS_DBLCLKS: InputManager counts clicks itself
    wc.lpfnWndProc = &Win32WindowHost::static_wnd_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;                  // the renderer paints every pixel
    wc.lpszClassName = kClassName;
    wc.hIcon = load_app_icon(false);
    wc.hIconSm = load_app_icon(true);
    RegisterClassExW(&wc);
    g_class_registered = true;
}

float Win32WindowHost::window_scale() const {
    const UINT dpi = hwnd_ ? GetDpiForWindow(hwnd_) : GetDpiForSystem();
    return dpi ? static_cast<float>(dpi) / 96.f : 1.f;
}

void Win32WindowHost::update_click_settings() {
    auto& in = window_->input();
    in.double_click_time_ms = static_cast<int>(GetDoubleClickTime());
    const float scale = window_ ? window_->dpi_scale() : 1.f;
    in.double_click_distance = std::max(2.f, static_cast<float>(GetSystemMetrics(SM_CXDOUBLECLK)) / 2.f) / scale;
}

// ------------------------------------------------------------------------------------------------ lifecycle

void Win32WindowHost::show() {
    ensure_class();
    if (hwnd_) return;
    const float system_scale = static_cast<float>(GetDpiForSystem()) / 96.f;
    const auto [style, ex_style] = compute_window_styles(window_->options());
    // A size given for the client area (dialogs laid out to the pixel) grows by the frame, keeping its centre.
    auto with_frame = [&](PixelRect r, float scale) {
        if (!window_->options().size_is_client) return r;
        RECT rc{0, 0, r.width(), r.height()};
        if (!AdjustWindowRectExForDpi(&rc, style, FALSE, ex_style, static_cast<UINT>(std::lround(scale * 96.f)))) return r;
        const int dw = (rc.right - rc.left) - r.width(), dh = (rc.bottom - rc.top) - r.height();
        return PixelRect{r.left - dw / 2, r.top - dh / 2, r.right + (dw - dw / 2), r.bottom + (dh - dh / 2)};
    };
    const PixelRect frame = with_frame(window_->compute_initial_frame(system_scale), system_scale);
    const HWND owner = reinterpret_cast<HWND>(window_->options().owner ? window_->options().owner->handle() : 0);
    const std::wstring title = to_wide(window_->title());
    hwnd_ = CreateWindowExW(ex_style, kClassName, title.c_str(), style, frame.left, frame.top, frame.width(), frame.height(),
                            owner, nullptr, GetModuleHandleW(nullptr), this);
    if (!hwnd_) return;
    { std::lock_guard<std::mutex> l(g_registry_mutex); registry()[hwnd_] = this; }
    window_->register_with_owner();
    window_->set_dpi_scale(window_scale());
    if (std::fabs(window_->dpi_scale() - system_scale) > 0.01f) {
        // The window landed on a monitor with a different scale: size it for that monitor and re-clamp.
        const PixelRect again = with_frame(window_->compute_initial_frame(window_->dpi_scale()), window_->dpi_scale());
        SetWindowPos(hwnd_, nullptr, again.left, again.top, again.width(), again.height(), SWP_NOZORDER | SWP_NOACTIVATE);
    }
    update_click_settings();
    apply_file_drop(window_->accepts_files());
    const HWND h = hwnd_;
    window_->initialize_dispatcher([h] { PostMessageW(h, WM_APP_INVOKE, 0, 0); });
    renderer_->try_initialize(hwnd_);
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    last_tick_counter_ = now.QuadPart;
    SetTimer(hwnd_, kTickTimer, kTickMilliseconds, nullptr);
    // WM_SIZE sent during CreateWindowEx is lost (not registered yet): run the first layout pass here.
    RECT client{};
    if (GetClientRect(hwnd_, &client)) on_size(client.right - client.left, client.bottom - client.top);
    const int show_cmd = window_->options().kind == WindowKind::Popup ? SW_SHOWNOACTIVATE : window_->start_maximized() ? SW_SHOWMAXIMIZED : SW_SHOW;
    if (!window_->options().start_hidden) {
        ShowWindow(hwnd_, show_cmd);
        UpdateWindow(hwnd_);
    }
    window_->notify_loaded();
}

int Win32WindowHost::run_message_loop() {
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

void Win32WindowHost::show_modal(Window& owner) {
    const HWND owner_hwnd = reinterpret_cast<HWND>(owner.handle());
    if (owner_hwnd) EnableWindow(owner_hwnd, FALSE);
    Window* const self = window_;
    show();
    MSG msg{};
    while (!self->is_modal_complete() && self->is_native_created()) {
        const BOOL r = GetMessageW(&msg, nullptr, 0, 0);
        if (r <= 0) {
            if (r == 0) PostQuitMessage(static_cast<int>(msg.wParam));   // WM_QUIT arrived: let the outer loop see it too
            break;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (owner_hwnd && IsWindow(owner_hwnd)) { EnableWindow(owner_hwnd, TRUE); SetActiveWindow(owner_hwnd); }
    if (self->is_native_created()) self->close();
}

void Win32WindowHost::destroy() { if (hwnd_) DestroyWindow(hwnd_); }

void Win32WindowHost::before_destroy() {
    // Before a modal dialog is destroyed its owner must be enabled again, or Windows activates another application.
    if (window_->is_modal() && window_->options().owner && window_->options().owner->handle() != 0)
        EnableWindow(reinterpret_cast<HWND>(window_->options().owner->handle()), TRUE);
}

void Win32WindowHost::set_title(const std::string& title) { if (hwnd_) SetWindowTextW(hwnd_, to_wide(title).c_str()); }

void Win32WindowHost::invalidate() { if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE); }

void Win32WindowHost::invalidate(const Rect& r) {
    if (!hwnd_) return;
    const float s = window_->dpi_scale();       // visual bounds are DIPs; InvalidateRect wants physical pixels
    RECT rc{static_cast<LONG>(std::floor(r.x * s)), static_cast<LONG>(std::floor(r.y * s)),
            static_cast<LONG>(std::ceil(r.right() * s)), static_cast<LONG>(std::ceil(r.bottom() * s))};
    InvalidateRect(hwnd_, &rc, FALSE);
}

PixelRect Win32WindowHost::screen_bounds() const {
    RECT r{};
    return hwnd_ && GetWindowRect(hwnd_, &r) ? PixelRect{static_cast<int>(r.left), static_cast<int>(r.top), static_cast<int>(r.right), static_cast<int>(r.bottom)} : PixelRect{};
}

std::pair<int, int> Win32WindowHost::point_to_screen(Point d) {
    const float s = window_->dpi_scale();
    POINT p{static_cast<LONG>(std::lround(d.x * s)), static_cast<LONG>(std::lround(d.y * s))};
    if (hwnd_) ClientToScreen(hwnd_, &p);
    return {p.x, p.y};
}

void Win32WindowHost::begin_system_move() {
    // Hands a drag in progress (button still down) to Windows' own move loop, so the window follows the pointer.
    if (!hwnd_ || (GetAsyncKeyState(VK_LBUTTON) & 0x8000) == 0) return;
    ReleaseCapture();
    SendMessageW(hwnd_, WM_NCLBUTTONDOWN, HTCAPTION, 0);
}

bool Win32WindowHost::try_get_placement(PixelRect& normal, bool& maximized) {
    if (!hwnd_) return false;
    WINDOWPLACEMENT wp{};
    wp.length = sizeof wp;
    if (!GetWindowPlacement(hwnd_, &wp)) return false;
    normal = {static_cast<int>(wp.rcNormalPosition.left), static_cast<int>(wp.rcNormalPosition.top), static_cast<int>(wp.rcNormalPosition.right), static_cast<int>(wp.rcNormalPosition.bottom)};
    maximized = wp.showCmd == SW_SHOWMAXIMIZED;
    return true;
}

void Win32WindowHost::set_accepts_files(bool accepts) { apply_file_drop(accepts); }
void Win32WindowHost::apply_file_drop(bool accept) { if (hwnd_) DragAcceptFiles(hwnd_, accept ? TRUE : FALSE); }

void Win32WindowHost::set_pointer_capture(bool captured) {
    if (!hwnd_) return;
    if (captured) { if (GetCapture() != hwnd_) SetCapture(hwnd_); }
    else if (GetCapture() == hwnd_) { releasing_capture_ = true; ReleaseCapture(); releasing_capture_ = false; }
}

Point Win32WindowHost::cursor_position() {
    POINT p{};
    GetCursorPos(&p);
    if (hwnd_) ScreenToClient(hwnd_, &p);
    const float s = window_->dpi_scale();
    return {static_cast<float>(p.x) / s, static_cast<float>(p.y) / s};
}

void Win32WindowHost::refresh_cursor() {
    if (hwnd_ && (pointer_inside_ || window_->input().mouse_capture.captured())) apply_cursor();
}

namespace {
/// HCURSORs made from picture cursors, by cursor (the weak pointer tells a reused address from the same cursor).
HCURSOR picture_cursor(const std::shared_ptr<Cursor>& c) {
    struct Entry { std::weak_ptr<Cursor> owner; HCURSOR handle; };
    static std::vector<Entry> cache;
    for (auto it = cache.begin(); it != cache.end();) {
        if (it->owner.expired()) { DestroyIcon(it->handle); it = cache.erase(it); continue; }
        if (it->owner.lock() == c) return it->handle;
        ++it;
    }
    const int w = c->width(), h = c->height();
    const auto& px = c->pixels();
    if (w <= 0 || h <= 0 || px.size() < static_cast<std::size_t>(w) * static_cast<std::size_t>(h)) return nullptr;
    BITMAPV5HEADER bi{};
    bi.bV5Size = sizeof bi; bi.bV5Width = w; bi.bV5Height = -h; bi.bV5Planes = 1; bi.bV5BitCount = 32; bi.bV5Compression = BI_BITFIELDS;
    bi.bV5RedMask = 0x00FF0000; bi.bV5GreenMask = 0x0000FF00; bi.bV5BlueMask = 0x000000FF; bi.bV5AlphaMask = 0xFF000000;
    void* bits = nullptr;
    HDC dc = GetDC(nullptr);
    HBITMAP color = CreateDIBSection(dc, reinterpret_cast<BITMAPINFO*>(&bi), DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(nullptr, dc);
    if (!color || !bits) return nullptr;
    std::memcpy(bits, px.data(), static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4);
    HBITMAP mask = CreateBitmap(w, h, 1, 1, nullptr);
    ICONINFO ii{};
    ii.fIcon = FALSE; ii.xHotspot = static_cast<DWORD>(c->hotspot_x()); ii.yHotspot = static_cast<DWORD>(c->hotspot_y());
    ii.hbmMask = mask; ii.hbmColor = color;
    HCURSOR hc = reinterpret_cast<HCURSOR>(CreateIconIndirect(&ii));
    DeleteObject(color); DeleteObject(mask);
    if (hc) cache.push_back({c, hc});
    return hc;
}
} // namespace

void Win32WindowHost::apply_cursor() {
    if (auto custom = window_->resolve_custom_cursor(cursor_position()))
        if (HCURSOR hc = picture_cursor(custom)) { SetCursor(hc); return; }
    const StandardCursor c = window_->resolve_cursor(cursor_position());
    SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(static_cast<int>(c))));
}

// ------------------------------------------------------------------------------------------------ message dispatch

bool Win32WindowHost::is_input_message(UINT m) {
    return (m >= WM_KEYFIRST && m <= WM_KEYLAST) || (m >= WM_MOUSEFIRST && m <= WM_MOUSELAST) || (m >= 0x0245 && m <= 0x0247) ||
           (m >= 0x010D && m <= 0x010F) || m == WM_MOUSELEAVE || m == WM_SYSCOMMAND;
}

LRESULT CALLBACK Win32WindowHost::static_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    Win32WindowHost* self = nullptr;
    if (msg == WM_NCCREATE) {
        self = static_cast<Win32WindowHost*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<Win32WindowHost*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (!self || !self->window_) return DefWindowProcW(hwnd, msg, wp, lp);
    try {
        return self->wnd_proc(hwnd, msg, wp, lp);
    } catch (...) {
        // An exception must never unwind through the Win32 frame (undefined behaviour): drop this message's handling and
        // keep the loop alive. Application code that wants to report errors should catch inside its own handlers.
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

LRESULT Win32WindowHost::wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    Window& w = *window_;
    // Hit testing and keyboard routing read bounds, so any pending layout must run first.
    if (is_input_message(msg)) w.update_layout();
    if (message_hook) {
        LRESULT result = 0;
        if (message_hook(msg, wp, lp, result)) return result;
    }
    switch (msg) {
        case WM_PAINT: paint(); return 0;
        case WM_ERASEBKGND: return 1;
        case WM_APP_INVOKE: if (auto* d = w.dispatcher()) d->drain(); return 0;
        case WM_TIMER: if (wp == kTickTimer) { on_tick(); return 0; } break;
        case WM_CLOSE:
            if (!w.raise_closing()) return 0;
            w.prepare_destroy();
            DestroyWindow(hwnd);
            return 0;
        case WM_ACTIVATE: w.notify_activated(LOWORD(wp) != WA_INACTIVE); break;
        case WM_MOUSEACTIVATE: if (w.options().kind == WindowKind::Popup) return MA_NOACTIVATE; break;   // popups never take activation
        case WM_DESTROY: on_destroy(hwnd); return 0;
        case WM_SIZE: on_size(LOWORD(lp), HIWORD(lp)); break;
        case WM_DPICHANGED: on_dpi_changed(wp, lp); return 0;
        case WM_DROPFILES: on_drop_files(reinterpret_cast<HDROP>(wp)); return 0;

        // The user is moving or sizing the frame: lets dockers tear off and re-dock.
        case WM_ENTERSIZEMOVE: w.notify_frame_changed(WindowFrameChange::MoveSizeStarted); break;
        case WM_MOVING: w.notify_frame_changed(WindowFrameChange::Moving); break;
        case WM_SIZING: w.notify_frame_changed(WindowFrameChange::Sizing); break;
        case WM_EXITSIZEMOVE: w.notify_frame_changed(WindowFrameChange::MoveSizeEnded); break;

        // ---- keyboard
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN: {
            const bool system = msg == WM_SYSKEYDOWN;
            const bool handled = w.process_key_down(key_args(wp, lp, system));
            if (system) {
                if (!handled) break;                          // Alt+F4, Alt+Space and friends reach DefWindowProc
                swallow_sys_key_up_ = static_cast<int>(wp);
            }
            return 0;
        }
        case WM_KEYUP:
        case WM_SYSKEYUP: {
            const bool system = msg == WM_SYSKEYUP;
            const bool handled = w.process_key_up(key_args(wp, lp, system));
            if (system) {
                const bool swallow = handled || swallow_sys_key_up_ == static_cast<int>(wp);
                swallow_sys_key_up_ = 0;
                if (!swallow) break;
            }
            return 0;
        }
        case WM_CHAR: {
            if (auto text = text_assembler_.feed(static_cast<char16_t>(wp))) w.process_text(std::move(*text));
            return 0;
        }
        case WM_SYSCHAR: if (wp == L' ') break; return 0;      // Alt+Space opens the system menu; others: no mnemonic beep
        case WM_SYSCOMMAND:
            if ((static_cast<int>(wp) & 0xFFF0) == SC_KEYMENU && lp == 0) { w.process_menu_key(); return 0; }   // Alt tapped alone / F10
            break;
        case WM_IME_COMPOSITION:
            if (lp & GCS_COMPSTR) w.process_composition(read_composition(hwnd));
            break;

        // ---- mouse
        case WM_MOUSEMOVE: on_mouse_move(wp, lp); return 0;
        case WM_LBUTTONDOWN: on_mouse_button(wp, lp, PointerButton::Left, true); return 0;
        case WM_LBUTTONUP: on_mouse_button(wp, lp, PointerButton::Left, false); return 0;
        case WM_RBUTTONDOWN: on_mouse_button(wp, lp, PointerButton::Right, true); return 0;
        case WM_RBUTTONUP: on_mouse_button(wp, lp, PointerButton::Right, false); break;     // DefWindowProc turns it into WM_CONTEXTMENU
        case WM_MBUTTONDOWN: on_mouse_button(wp, lp, PointerButton::Middle, true); return 0;
        case WM_MBUTTONUP: on_mouse_button(wp, lp, PointerButton::Middle, false); return 0;
        case WM_XBUTTONDOWN: on_mouse_button(wp, lp, xbutton_from_wparam(static_cast<std::int64_t>(wp)), true); return TRUE;
        case WM_XBUTTONUP: on_mouse_button(wp, lp, xbutton_from_wparam(static_cast<std::int64_t>(wp)), false); return TRUE;
        case WM_MOUSEWHEEL: on_mouse_wheel(wp, lp, false); return 0;
        case WM_MOUSEHWHEEL: on_mouse_wheel(wp, lp, true); return 0;
        case WM_MOUSELEAVE:
            tracking_leave_ = false; pointer_inside_ = false; last_move_x_ = -1;
            w.process_pointer_leave();
            return 0;
        case WM_CAPTURECHANGED:
            if (reinterpret_cast<HWND>(lp) != hwnd_ && !releasing_capture_) w.process_capture_lost();
            return 0;
        case WM_CANCELMODE: w.process_capture_lost(); break;
        case WM_SETCURSOR:
            if (reinterpret_cast<HWND>(wp) == hwnd_ && LOWORD(lp) == HTCLIENT) { apply_cursor(); return TRUE; }
            break;

        // ---- pen
        case WM_POINTERDOWN:
        case WM_POINTERUPDATE:
        case WM_POINTERUP:
            if (try_handle_pen(msg, wp)) return 0;
            break;
        case WM_POINTERCAPTURECHANGED:
            if (pen_button_ != PointerButton::None) { pen_button_ = PointerButton::None; w.process_capture_lost(); return 0; }
            break;
        default: break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void Win32WindowHost::on_destroy(HWND hwnd) {
    KillTimer(hwnd, kTickTimer);
    renderer_->shutdown();
    std::vector<const Window*> still_open;
    {
        std::lock_guard<std::mutex> l(g_registry_mutex);
        registry().erase(hwnd);
        for (auto& [h, host] : registry()) if (host->window_) still_open.push_back(host->window_);
    }
    hwnd_ = nullptr;
    Window* const w = window_;
    auto& app = Application::current();
    const bool quit = Window::should_quit_after_close(*w, app.shutdown_mode, app.main_window, still_open);
    // Without WM_QUIT, GetMessage never returns and the process outlives its last window. Tool windows, popups and
    // dialogs never end the application. Post it before notifying: the owner may delete the window (and this host) in Closed.
    if (quit) PostQuitMessage(0);
    w->notify_destroyed();
}

void Win32WindowHost::on_size(int w, int h) {
    if (w <= 0 || h <= 0) return;                // minimised
    window_->set_client_size(w, h);              // layout size follows the client area, so maximise and resize re-lay out content
    renderer_->resize(static_cast<std::uint32_t>(w), static_cast<std::uint32_t>(h));
    window_->invalidate_window();
}

void Win32WindowHost::on_dpi_changed(WPARAM wp, LPARAM lp) {
    window_->set_dpi_scale(static_cast<float>(std::max<unsigned>(1, LOWORD(wp))) / 96.f);
    const RECT* r = reinterpret_cast<const RECT*>(lp);
    SetWindowPos(hwnd_, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
    RECT c{};
    if (GetClientRect(hwnd_, &c)) on_size(c.right - c.left, c.bottom - c.top);    // WM_SIZE does not arrive when the size is unchanged
    update_click_settings();
    window_->notify_dpi_changed();
}

void Win32WindowHost::on_tick() {
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    const double dt = std::min(0.1, std::max(0.0, static_cast<double>(now.QuadPart - last_tick_counter_) / counter_frequency_));
    last_tick_counter_ = now.QuadPart;
    window_->tick_all(dt);
}

// ------------------------------------------------------------------------------------------------ keyboard

KeyEventArgs Win32WindowHost::key_args(WPARAM wp, LPARAM lp, bool system) const {
    KeyEventArgs k;
    k.key = key_from_virtual_key(static_cast<int>(wp));
    k.ctrl = key_down(VK_CONTROL);
    k.shift = key_down(VK_SHIFT);
    k.alt = key_down(VK_MENU);
    k.system = system;
    k.repeat = parse_key_lparam(static_cast<std::int64_t>(lp)).is_repeat;
    return k;
}

std::string Win32WindowHost::read_composition(HWND hwnd) const {
    HIMC ctx = ImmGetContext(hwnd);
    if (!ctx) return {};
    const LONG bytes = ImmGetCompositionStringW(ctx, GCS_COMPSTR, nullptr, 0);
    std::wstring s(bytes > 0 ? static_cast<std::size_t>(bytes) / sizeof(wchar_t) : 0, L'\0');
    if (bytes > 0) ImmGetCompositionStringW(ctx, GCS_COMPSTR, s.data(), static_cast<DWORD>(bytes));
    ImmReleaseContext(hwnd, ctx);
    return to_utf8(s);
}

// ------------------------------------------------------------------------------------------------ mouse

PointerEventArgs Win32WindowHost::mouse_args(WPARAM wp, int x, int y, PointerButton button) const {
    PointerEventArgs e;
    e.position = to_dips(static_cast<float>(x), static_cast<float>(y), window_->dpi_scale());
    e.button = button;
    e.kind = PointerKind::Mouse;
    e.buttons = buttons_from_wparam(static_cast<std::int64_t>(wp));
    e.ctrl = ctrl_from_wparam(static_cast<std::int64_t>(wp));
    e.shift = shift_from_wparam(static_cast<std::int64_t>(wp));
    e.alt = key_down(VK_MENU);
    e.timestamp_ms = static_cast<std::int64_t>(GetMessageTime());
    return e;
}

void Win32WindowHost::on_mouse_move(WPARAM wp, LPARAM lp) {
    const auto [x, y] = point_from_lparam(static_cast<std::int64_t>(lp));
    if (!tracking_leave_) {
        TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, hwnd_, 0};
        TrackMouseEvent(&t);
        tracking_leave_ = true;
    }
    pointer_inside_ = true;
    const unsigned buttons = static_cast<unsigned>(buttons_from_wparam(static_cast<std::int64_t>(wp)));
    if (x == last_move_x_ && y == last_move_y_ && buttons == last_move_buttons_) return;   // Windows repeats moves after layout changes
    last_move_x_ = x; last_move_y_ = y; last_move_buttons_ = buttons;
    window_->process_pointer_moved(mouse_args(wp, x, y, PointerButton::None));
    if (window_->input().mouse_capture.captured()) apply_cursor();
}

void Win32WindowHost::on_mouse_button(WPARAM wp, LPARAM lp, PointerButton button, bool down) {
    const auto [x, y] = point_from_lparam(static_cast<std::int64_t>(lp));
    const PointerEventArgs e = mouse_args(wp, x, y, button);
    if (down) window_->process_pointer_pressed(e); else window_->process_pointer_released(e);
}

void Win32WindowHost::on_mouse_wheel(WPARAM wp, LPARAM lp, bool horizontal) {
    const auto [sx, sy] = point_from_lparam(static_cast<std::int64_t>(lp));   // wheel messages carry SCREEN coordinates
    POINT pt{sx, sy};
    ScreenToClient(hwnd_, &pt);
    PointerEventArgs e = mouse_args(wp, pt.x, pt.y, PointerButton::None);
    e.wheel_delta = wheel_delta_from_wparam(static_cast<std::int64_t>(wp));
    e.horizontal_wheel = horizontal;
    window_->process_pointer_wheel(e);
}

// ------------------------------------------------------------------------------------------------ pen (WM_POINTER)

bool Win32WindowHost::try_handle_pen(UINT msg, WPARAM wp) {
    if (!window_->pen_input_enabled) return false;       // pens then act as a mouse through the promoted mouse messages
    const UINT32 id = GET_POINTERID_WPARAM(wp);
    POINTER_INPUT_TYPE type{};
    if (!GetPointerType(id, &type) || type != PT_PEN) return false;
    POINTER_PEN_INFO info{};
    if (!GetPointerPenInfo(id, &info)) return false;
    const POINTER_INFO& pi = info.pointerInfo;

    // Physical-pixel position, refined to sub-pixel from the pen's HIMETRIC coordinates when the device rectangles allow.
    float px = static_cast<float>(pi.ptPixelLocation.x), py = static_cast<float>(pi.ptPixelLocation.y);
    RECT dev{}, disp{};
    if (GetPointerDeviceRects(pi.sourceDevice, &dev, &disp)) {
        if (auto p = himetric_to_screen(pi.ptHimetricLocation.x, pi.ptHimetricLocation.y, dev.left, dev.top, dev.right, dev.bottom,
                                        disp.left, disp.top, disp.right, disp.bottom)) { px = p->first; py = p->second; }
    }
    POINT origin{0, 0};
    ClientToScreen(hwnd_, &origin);
    px -= static_cast<float>(origin.x); py -= static_cast<float>(origin.y);

    const bool in_contact = (pi.pointerFlags & POINTER_FLAG_INCONTACT) != 0;
    PointerEventArgs e;
    e.position = to_dips(px, py, window_->dpi_scale());
    e.kind = PointerKind::Pen;
    e.pressure = pen_pressure(info.pressure, info.penMask, in_contact);
    e.eraser = pen_is_eraser(info.penFlags);
    e.ctrl = key_down(VK_CONTROL); e.shift = key_down(VK_SHIFT); e.alt = key_down(VK_MENU);
    e.timestamp_ms = static_cast<std::int64_t>(GetMessageTime());
    const PointerButton button = pen_barrel(info.penFlags) ? PointerButton::Right : PointerButton::Left;
    switch (msg) {
        case WM_POINTERDOWN: pen_button_ = button; e.button = button; window_->process_pointer_pressed(e); break;
        case WM_POINTERUPDATE: e.button = in_contact ? pen_button_ : PointerButton::None; window_->process_pointer_moved(e); break;
        case WM_POINTERUP: e.button = pen_button_ != PointerButton::None ? pen_button_ : button; window_->process_pointer_released(e); pen_button_ = PointerButton::None; break;
        default: return false;
    }
    return true;
}

// ------------------------------------------------------------------------------------------------ file drop

void Win32WindowHost::on_drop_files(HDROP drop) {
    std::vector<std::string> files;
    const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
    for (UINT i = 0; i < count; ++i) {
        const UINT len = DragQueryFileW(drop, i, nullptr, 0);
        std::wstring path(len, L'\0');
        DragQueryFileW(drop, i, path.data(), len + 1);
        files.push_back(to_utf8(path));
    }
    POINT pt{};
    DragQueryPoint(drop, &pt);
    DragFinish(drop);
    const Point p = to_dips(static_cast<float>(pt.x), static_cast<float>(pt.y), window_->dpi_scale());
    if (!files.empty()) window_->raise_files_dropped(std::move(files), p);
}

// ------------------------------------------------------------------------------------------------ painting

std::vector<Rect> Win32WindowHost::read_update_region() {
    std::vector<Rect> result;
    if (!hwnd_) return result;
    HRGN rgn = CreateRectRgn(0, 0, 0, 0);
    if (!rgn) return result;
    if (GetUpdateRgn(hwnd_, rgn, FALSE) > NULLREGION) {         // ERROR (0) and NULLREGION (1) draw nothing special
        const DWORD size = GetRegionData(rgn, 0, nullptr);
        if (size != 0) {
            std::vector<std::uint8_t> buffer(size);
            if (GetRegionData(rgn, size, reinterpret_cast<RGNDATA*>(buffer.data())) != 0)
                for (const auto& r : parse_region_rects(buffer.data(), buffer.size()))
                    result.push_back({static_cast<float>(r[0]), static_cast<float>(r[1]), static_cast<float>(r[2] - r[0]), static_cast<float>(r[3] - r[1])});
        }
    }
    DeleteObject(rgn);
    return result;
}

void Win32WindowHost::paint() {
    // Layout first, outside BeginPaint: a pass that invalidates more of the window is then absorbed by this paint.
    window_->update_layout();
    // The update region as separate rectangles (BeginPaint reports only the bounding box and validates the region).
    std::vector<Rect> dirty = read_update_region();
    PAINTSTRUCT ps{};
    HDC hdc = BeginPaint(hwnd_, &ps);
    const DisplayList list = window_->build_display_list();
    if (dirty.empty() && ps.rcPaint.right > ps.rcPaint.left && ps.rcPaint.bottom > ps.rcPaint.top)
        dirty.push_back({static_cast<float>(ps.rcPaint.left), static_cast<float>(ps.rcPaint.top),
                         static_cast<float>(ps.rcPaint.right - ps.rcPaint.left), static_cast<float>(ps.rcPaint.bottom - ps.rcPaint.top)});
    // Dirty rectangles stay in physical pixels: the native renderer presents in pixels and converts them for clipping.
    bool drawn = false;
    char force_gdi[4] = {};
    const DWORD n = GetEnvironmentVariableA("IUI_FORCE_GDI", force_gdi, sizeof force_gdi);
    if (!(n == 1 && force_gdi[0] == '1') && renderer_->is_available()) drawn = renderer_->render(list.commands(), dirty);
    if (!drawn) paint_gdi_fallback(hdc, list);
    EndPaint(hwnd_, &ps);
}

void Win32WindowHost::paint_gdi_fallback(HDC hdc, const DisplayList& list) {
    // Minimal GDI drawing (rectangles and text) so a machine without the native renderer still shows something usable.
    const float s = window_->dpi_scale();
    SetBkMode(hdc, TRANSPARENT);
    auto bgr = [](Color c) { return static_cast<COLORREF>(((c & 0xFF) << 16) | (c & 0xFF00) | ((c >> 16) & 0xFF)); };
    for (const DrawCommand& c : list.commands()) {
        const RECT r{static_cast<LONG>(c.rect.x * s), static_cast<LONG>(c.rect.y * s), static_cast<LONG>(c.rect.right() * s), static_cast<LONG>(c.rect.bottom() * s)};
        if (c.kind == DrawKind::FillRect || c.kind == DrawKind::StrokeRect || c.kind == DrawKind::Text) {
            HBRUSH brush = CreateSolidBrush(bgr(c.color));
            if (c.kind == DrawKind::FillRect) FillRect(hdc, &r, brush);
            else if (c.kind == DrawKind::StrokeRect) FrameRect(hdc, &r, brush);
            else {
                SetTextColor(hdc, bgr(c.color));
                const std::wstring text = to_wide(c.text);
                RECT tr = r;
                DrawTextW(hdc, text.c_str(), static_cast<int>(text.size()), &tr, DT_LEFT | DT_TOP | DT_NOPREFIX | DT_SINGLELINE);
            }
            DeleteObject(brush);
        }
    }
}

} // namespace iui::win32
