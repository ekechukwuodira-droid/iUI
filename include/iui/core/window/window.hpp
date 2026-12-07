// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// The platform-neutral top-level window: layout, input routing, popups, dialogs, ownership. It never touches a native
// API; the IWindowHost supplied by the active platform connector owns the native surface and feeds events in through
// the process_* / notify_* methods.
#pragma once
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "iui/core/app/dispatcher.hpp"
#include "iui/core/input/routing/input.hpp"
#include "iui/core/platform/platform.hpp"
#include "iui/core/visual/visual.hpp"
#include "iui/core/window/document_prompts.hpp"

namespace iui {

enum class WindowKind { Normal, Tool, Dialog, Popup };
enum class WindowStartupLocation { Default, CenterScreen, CenterOwner, Manual };
enum class ShutdownMode { OnLastWindowClose, OnMainWindowClose };
enum class DialogResult { None, Ok, Cancel, Yes, No, Accept = Ok };
enum class WindowFrameChange { MoveSizeStarted, Moving, Sizing, MoveSizeEnded };

struct WindowOptions {
    WindowKind kind = WindowKind::Normal;
    Window* owner = nullptr;
    std::optional<bool> show_in_taskbar, resizable;
    bool topmost = false;
    WindowStartupLocation startup_location = WindowStartupLocation::Default;
    std::optional<std::pair<int, int>> position;
    bool light_dismiss = true;
    std::optional<std::string> placement_key;
    /// The width and height given to the window are its client area (the frame and title bar are added around it).
    bool size_is_client = false;
    /// Create the native window and its renderer but never show it (headless rendering: command-line tools, tests).
    bool start_hidden = false;
    bool taskbar_button() const { return show_in_taskbar.value_or(kind == WindowKind::Normal); }
    bool is_resizable() const { return resizable.value_or(kind == WindowKind::Normal || kind == WindowKind::Tool); }
};

/// Initial window placement: size clamped to the monitor work area, position by startup location.
struct WindowPlacementMath {
    static constexpr int kDefaultOffset = 48;
    static PixelRect place(int width, int height, const PixelRect& work, const std::optional<PixelRect>& owner,
                           WindowStartupLocation location, const std::optional<std::pair<int, int>>& position);
    static PixelRect clamp_into(const PixelRect& r, const PixelRect& work);
    static PixelRect place_popup(const PixelRect& anchor, int width, int height, const PixelRect& work);
};

/// Saved window placements keyed by name (line-based text file).
class WindowPlacementStore {
public:
    struct Entry { int left = 0, top = 0, right = 0, bottom = 0; bool maximized = false; };
    explicit WindowPlacementStore(std::string file_path = {});
    bool try_get(const std::string& key, Entry& out) const;
    void set(const std::string& key, const Entry& e) { entries_[key] = e; }
    void save() const;
    std::string serialize() const;
    void load(const std::string& text);
    /// The saved rectangle restored inside the work area (re-placed when it is on no monitor).
    static PixelRect restore(const Entry& e, const PixelRect& work, bool on_any_monitor);
private:
    std::map<std::string, Entry> entries_;
    std::string path_;
};

struct FileDropArgs { std::vector<std::string> files; Point position; bool handled = false; };
using FileDropEventArgs = FileDropArgs;
struct CloseArgs { bool cancel = false; };

class Window final : public Visual {
public:
    Window(std::string title, int width, int height, WindowOptions options = {});
    ~Window() override;

    // ---- host
    IWindowHost& host();
    bool is_native_created() const { return host_ && host_->is_created(); }
    std::intptr_t handle() const { return host_ ? host_->native_handle() : 0; }

    // ---- state
    InputManager& input() { return input_; }
    Dispatcher* dispatcher() { return dispatcher_.get(); }
    float dpi_scale() const { return dpi_scale_; }
    WindowOptions& options() { return options_; }
    const std::string& title() const { return title_; }
    void set_title(std::string t);
    Visual* content() const { return content_; }
    void set_content(std::unique_ptr<Visual> v);
    Visual& overlay_layer() { return *overlay_; }
    bool pen_input_enabled = true;

    Event<> loaded, closed, dpi_changed, activated, deactivated, menu_key_requested;
    Event<CloseArgs&> closing;
    Event<WindowFrameChange> frame_changed;
    Event<FileDropArgs&> files_dropped;
    Event<const TextInputEventArgs&> text_composition;

    // ---- layout and painting
    void update_layout();
    DisplayList build_display_list();
    /// Advances animated visuals (level meters, ...) by delta seconds. Hosts call it once per frame.
    void tick_all(double delta_seconds);
    void invalidate_window();

    // ---- lifecycle
    void show();
    int run_message_loop();
    void close();
    void notify_loaded() { loaded.emit(); }
    bool raise_closing();
    void prepare_destroy();
    void notify_destroyed();
    void initialize_dispatcher(std::function<void()> wake);
    void set_dpi_scale(float s) { dpi_scale_ = s > 0 ? s : 1; }
    void notify_dpi_changed() { dpi_changed.emit(); }
    void set_client_size(int width_px, int height_px);
    /// The size to open with (in DIPs; see WindowOptions::size_is_client). Takes effect when the window is shown.
    void set_requested_size(int width, int height) { requested_width_ = width; requested_height_ = height; }

    // ---- input sink (host -> window)
    bool process_key_down(KeyEventArgs e);
    bool process_key_up(KeyEventArgs e);
    void process_text(std::string utf8);
    void process_menu_key() { menu_key_requested.emit(); }
    void process_composition(const std::string& utf8);
    void process_pointer_pressed(PointerEventArgs e);
    void process_pointer_moved(PointerEventArgs e);
    void process_pointer_released(PointerEventArgs e);
    void process_pointer_wheel(PointerEventArgs e);
    void process_pointer_leave();
    void process_capture_lost() { input_.mouse_capture.release(); }
    StandardCursor resolve_cursor(Point dips);
    /// The picture cursor at a point (none while override_cursor is set).
    std::shared_ptr<Cursor> resolve_custom_cursor(Point dips);
    void refresh_cursor() { if (host_) host_->refresh_cursor(); }
    std::optional<StandardCursor> override_cursor;
    Point cursor_position();

    // ---- files
    bool accepts_files() const { return accepts_files_; }
    void set_accepts_files(bool v);
    bool raise_files_dropped(std::vector<std::string> files, Point position);

    // ---- ownership, activation, popups, dialogs
    Window* owner() const { return options_.owner; }
    const std::vector<Window*>& owned_windows() const { return owned_; }
    bool is_active() const { return active_; }
    bool is_modal() const { return modal_; }
    bool is_modal_complete() const { return modal_done_; }
    DialogResult dialog_result() const { return dialog_result_; }
    void set_dialog_result(DialogResult r);
    void notify_activated(bool active);
    void notify_frame_changed(WindowFrameChange c) { frame_changed.emit(c); }
    void dismiss_popups(Window* except = nullptr);
    /// Shows a light-dismiss popup below the anchor (window DIPs), flipping above when needed. The caller owns it.
    std::unique_ptr<Window> show_popup(std::unique_ptr<Visual> content, const Rect& anchor_dips, float width_dips, float height_dips);
    DialogResult show_dialog(Window& owner);

    // ---- screen geometry
    PixelRect screen_bounds() const { return host_ ? host_->screen_bounds() : PixelRect{}; }
    std::pair<int, int> point_to_screen(Point dips);
    PixelRect screen_rect_of(const Rect& dips);
    void begin_system_move() { if (host_) host_->begin_system_move(); }
    PixelRect compute_initial_frame(float scale);
    bool start_maximized() const;
    void register_with_owner();

    static Window* active_window() { return active_window_; }
    static Event<>& active_window_changed();
    static WindowPlacementStore* placement_store;
    static bool should_quit_after_close(const Window& closing, ShutdownMode mode, const Window* main, const std::vector<const Window*>& still_open);

protected:
    Size measure_core(Size available) override;
    void arrange_core(const Rect& r) override;
    void on_descendant_render_invalidated(Visual& source) override;
    void on_descendant_cursor_changed(Visual&) override { refresh_cursor(); }

private:
    IWindowHost& ensure_host();
    void save_placement();
    void after_destroyed();
    void on_capture_changed(Visual* v);

    std::unique_ptr<IWindowHost> host_;
    InputManager input_;
    std::unique_ptr<Dispatcher> dispatcher_;
    WindowOptions options_;
    std::string title_;
    Visual* content_ = nullptr;
    Visual* overlay_ = nullptr;
    // Hover tooltips (a ToolTipPresenter, kept as Visual so this header stays below the controls layer).
    std::unique_ptr<Visual> tooltips_;
    void update_tooltip(const PointerEventArgs& e);
    void dismiss_tooltip(bool left_window = false);
    float dpi_scale_ = 1;
    int requested_width_, requested_height_;
    bool closed_raised_ = false, modal_ = false, modal_done_ = false, accepts_files_ = false, active_ = false;
    DialogResult dialog_result_ = DialogResult::None;
    std::vector<Window*> owned_;
    static Window* active_window_;
};

/// The host used when no platform connector is registered: nothing visible, everything testable.
std::unique_ptr<IWindowHost> create_headless_window_host();

/// The application object: main window and shutdown policy.
class Application {
public:
    static Application& current();
    ShutdownMode shutdown_mode = ShutdownMode::OnLastWindowClose;
    Window* main_window = nullptr;
    /// Shows the window and runs the host's message loop until quit. Headless returns 0 immediately.
    static int run(Window& main);
};

} // namespace iui
