// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// The platform connector contract. iui::core never includes an OS or toolkit header; a connector implements these
// interfaces once and registers itself with PlatformServices::register_platform() before the first window.
#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "iui/core/rendering/display_list/display_list.hpp"
#include "iui/core/base/geometry.hpp"
#include "iui/core/input/types/input_types.hpp"
#include "iui/core/text/text.hpp"

namespace iui {

class Window;

/// Integer rectangle in physical (screen) pixels.
struct PixelRect {
    int left = 0, top = 0, right = 0, bottom = 0;
    int width() const { return right - left; }
    int height() const { return bottom - top; }
    bool is_empty() const { return width() <= 0 || height() <= 0; }
    bool intersects(const PixelRect& o) const { return left < o.right && o.left < right && top < o.bottom && o.top < bottom; }
    friend bool operator==(const PixelRect& a, const PixelRect& b) {
        return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom;
    }
};

struct RenderDiagnostics {
    std::int64_t frames = 0, dirty_frames = 0, full_frames = 0, recoveries = 0, failures = 0;
    int dirty_rect_count = 0, last_status = 0;
    std::uint64_t device_generation = 0;
};

/// Turns a DisplayList into pixels (Direct2D, Skia, Metal, a software rasteriser...). Rectangles are in output pixels.
class IRenderBackend {
public:
    virtual ~IRenderBackend() = default;
    virtual bool is_available() const = 0;
    virtual const RenderDiagnostics& diagnostics() const = 0;
    virtual bool resize(std::uint32_t width_px, std::uint32_t height_px) = 0;
    /// `dirty_px` limits the redraw when the backend retains its frame (empty = whole surface).
    virtual bool render(const std::vector<DrawCommand>& commands, const std::vector<Rect>& dirty_px) = 0;
    /// Renders off-screen to a PNG/JPEG file. Negative = failure.
    virtual int render_to_image(const std::vector<DrawCommand>& commands, std::uint32_t width, std::uint32_t height,
                                std::uint32_t background_argb, const std::string& path, bool jpeg, float quality, float dpi) = 0;
    /// Renders off-screen directly into a caller-provided top-down 32bpp BGRA buffer (stride >= width * 4).
    /// Negative = failure or unsupported.
    virtual int render_to_bgra(const std::vector<DrawCommand>&, std::uint32_t, std::uint32_t,
                               std::uint32_t, std::uint8_t*, std::uint32_t) { return -1; }
    virtual bool update_rgba_surface(std::uint32_t id, std::uint32_t width, std::uint32_t height,
                                     const std::uint8_t* rgba, std::size_t rgba_bytes, std::uint32_t stride = 0) = 0;
    virtual bool update_rgba_surface_rect(std::uint32_t id, std::uint32_t width, std::uint32_t height, std::uint32_t x, std::uint32_t y,
                                          std::uint32_t rect_width, std::uint32_t rect_height,
                                          const std::uint8_t* rgba, std::size_t rgba_bytes, std::uint32_t stride = 0) = 0;
    virtual void release_rgba_surface(std::uint32_t id) = 0;
};

/// The native side of one Window: creates the native surface, pumps native events into Window::process_* and
/// Window::notify_*, and presents Window::build_display_list() through its IRenderBackend.
class IWindowHost {
public:
    virtual ~IWindowHost() = default;
    virtual void attach(Window& window) = 0;
    /// Opaque native handle (HWND, NSWindow*, X11 Window...). Zero while no native window exists.
    virtual std::intptr_t native_handle() const = 0;
    virtual bool is_created() const = 0;
    virtual IRenderBackend* renderer() = 0;
    virtual PixelRect screen_bounds() const = 0;
    virtual void show() = 0;                       // must end by calling window.notify_loaded()
    virtual void destroy() = 0;                    // reports back through window.notify_destroyed()
    virtual void before_destroy() = 0;
    virtual int run_message_loop() = 0;
    virtual void show_modal(Window& owner) = 0;    // nested loop until window.is_modal_complete()
    virtual void set_title(const std::string& title) = 0;
    virtual void invalidate() = 0;
    virtual void invalidate(const Rect& dip_bounds) = 0;
    virtual void set_pointer_capture(bool captured) = 0;
    virtual void refresh_cursor() = 0;
    virtual Point cursor_position() = 0;           // window DIPs
    virtual std::pair<int, int> point_to_screen(Point dips) = 0;
    virtual void begin_system_move() = 0;
    virtual void set_accepts_files(bool accepts) = 0;
    virtual bool try_get_placement(PixelRect& normal_bounds, bool& maximized) = 0;
};

// ----------------------------------------------------------------------------- optional services

class IClipboardBackend {
public:
    virtual ~IClipboardBackend() = default;
    virtual void set_content(const std::optional<std::string>& text, const std::map<std::string, std::vector<std::uint8_t>>* formats) = 0;
    virtual std::string get_text() = 0;
    virtual bool contains(const std::string& format) = 0;
    virtual std::optional<std::vector<std::uint8_t>> get_data(const std::string& format) = 0;
    virtual std::optional<std::vector<std::uint8_t>> get_dib() = 0;
    virtual std::vector<std::string> get_files() = 0;
};

struct FileFilter {
    std::string name, patterns;
    static FileFilter all_files() { return {"All Files", "*.*"}; }
    /// Parses legacy NUL-separated list "Name\0*.ext;*.ext2\0Name2\0*.*\0".
    static std::vector<FileFilter> parse(std::string_view legacy);
};

class IFileDialogService {
public:
    virtual ~IFileDialogService() = default;
    virtual void set_owner(std::intptr_t owner) = 0;
    virtual std::optional<std::string> open_file(const std::vector<FileFilter>&, const std::string& title) = 0;
    virtual std::optional<std::string> save_file(const std::string& suggested, const std::vector<FileFilter>&, const std::string& default_ext, const std::string& title) = 0;
    virtual std::vector<std::string> open_files(const std::vector<FileFilter>&, const std::string& title) = 0;
};

enum class MessageButtons { Ok, YesNo, YesNoCancel };
enum class MessageIcon { None, Warning, Error };
enum class MessageResult { Ok, Yes, No, Cancel };

class IMessageService {
public:
    virtual ~IMessageService() = default;
    virtual MessageResult show(std::intptr_t owner, const std::string& caption, const std::string& text, MessageButtons, MessageIcon) = 0;
};

class IScreenService {
public:
    virtual ~IScreenService() = default;
    virtual PixelRect work_area_for(std::intptr_t owner, const std::optional<PixelRect>& near_rect) = 0;
    virtual bool is_on_any_monitor(const PixelRect& r) = 0;
};

class IFontCatalog {
public:
    virtual ~IFontCatalog() = default;
    virtual std::string source() const = 0;
    virtual std::vector<std::string> families() = 0;
};

/// Glyph outlines as M/L/C/Z path data, laid out exactly like the renderer draws text.
class ITextOutlineProvider {
public:
    virtual ~ITextOutlineProvider() = default;
    virtual bool is_available() const = 0;
    virtual std::optional<std::string> get_outline(const std::string& text, const std::string& family,
                                                   float size, int weight, bool italic) = 0;
};

class ISystemSpellChecker {
public:
    virtual ~ISystemSpellChecker() = default;
    virtual bool is_available(const std::string& language_tag) = 0;
    virtual std::vector<std::pair<int, int>> check(const std::string& language_tag, const std::string& utf8) = 0;
    virtual std::vector<std::string> suggest(const std::string& language_tag, const std::string& word, int max) = 0;
};

class ICursorHandleProvider {
public:
    virtual ~ICursorHandleProvider() = default;
    virtual std::intptr_t create_handle(StandardCursor cursor) = 0;
    virtual void destroy_handle(std::intptr_t handle) = 0;
};

class IPlatform {
public:
    virtual ~IPlatform() = default;
    virtual std::string name() const = 0;
    virtual std::unique_ptr<IWindowHost> create_window_host(Window& window) = 0;
    // Every service is optional (null = headless behaviour).
    virtual IClipboardBackend* clipboard() { return nullptr; }
    virtual IFileDialogService* file_dialogs() { return nullptr; }
    virtual IMessageService* messages() { return nullptr; }
    virtual IScreenService* screens() { return nullptr; }
    virtual ICursorHandleProvider* cursors() { return nullptr; }
    virtual std::shared_ptr<ITextMeasurer> text_measurer() { return nullptr; }
    virtual IFontCatalog* fonts() { return nullptr; }
    virtual ITextOutlineProvider* text_outlines() { return nullptr; }
    virtual ISystemSpellChecker* system_spelling() { return nullptr; }
};

/// The active connector. With none registered iUI runs headless: layout, input routing and display lists all work;
/// nothing is shown.
class PlatformServices {
public:
    static void register_platform(std::shared_ptr<IPlatform> platform);
    static void unregister();
    static IPlatform* current();
    static int version();
    // Services with headless fallbacks.
    static IScreenService& screens();
    static IMessageService& messages();
    static IFileDialogService& file_dialogs();
    static ICursorHandleProvider* cursors();
    static IFontCatalog* fonts();
    static ITextOutlineProvider* text_outlines();
    static ISystemSpellChecker* system_spelling();
};

} // namespace iui
