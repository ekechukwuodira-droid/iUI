// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/window/window.hpp"
#include "iui/core/controls/overlays/overlays.hpp"
#include "iui/core/animation/timeline/timeline.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

namespace iui {

// ----------------------------------------------------------------------------- headless host
namespace {
class HeadlessHost final : public IWindowHost {
public:
    void attach(Window& w) override { window_ = &w; }
    std::intptr_t native_handle() const override { return 0; }
    bool is_created() const override { return false; }
    IRenderBackend* renderer() override { return nullptr; }
    PixelRect screen_bounds() const override { return {}; }
    void show() override { if (window_) window_->notify_loaded(); }
    void destroy() override {}
    void before_destroy() override {}
    int run_message_loop() override { return 0; }
    void show_modal(Window&) override { show(); }
    void set_title(const std::string&) override {}
    void invalidate() override {}
    void invalidate(const Rect&) override {}
    void set_pointer_capture(bool) override {}
    void refresh_cursor() override {}
    Point cursor_position() override { return window_ ? window_->input().last_pointer_position() : Point{}; }
    std::pair<int, int> point_to_screen(Point d) override { return {static_cast<int>(std::lround(d.x)), static_cast<int>(std::lround(d.y))}; }
    void begin_system_move() override {}
    void set_accepts_files(bool) override {}
    bool try_get_placement(PixelRect&, bool&) override { return false; }
private:
    Window* window_ = nullptr;
};
} // namespace

std::unique_ptr<IWindowHost> create_headless_window_host() { return std::make_unique<HeadlessHost>(); }

// ----------------------------------------------------------------------------- placement math
PixelRect WindowPlacementMath::place(int width, int height, const PixelRect& work, const std::optional<PixelRect>& owner,
                                     WindowStartupLocation location, const std::optional<std::pair<int, int>>& position) {
    const int w = std::max(1, std::min(width, work.width()));
    const int h = std::max(1, std::min(height, work.height()));
    int x, y;
    if (location == WindowStartupLocation::CenterOwner && owner && !owner->is_empty()) {
        x = owner->left + (owner->width() - w) / 2; y = owner->top + (owner->height() - h) / 2;
    } else if (location == WindowStartupLocation::CenterScreen || location == WindowStartupLocation::CenterOwner) {
        x = work.left + (work.width() - w) / 2; y = work.top + (work.height() - h) / 2;
    } else if (location == WindowStartupLocation::Manual && position) {
        x = position->first; y = position->second;
    } else {
        // A window nearly as large as the work area starts at its corner; others cascade in a little.
        x = work.left + std::min(kDefaultOffset, work.width() - w);
        y = work.top + std::min(kDefaultOffset, work.height() - h);
    }
    return clamp_into({x, y, x + w, y + h}, work);
}

PixelRect WindowPlacementMath::clamp_into(const PixelRect& r, const PixelRect& work) {
    const int w = std::min(r.width(), work.width()), h = std::min(r.height(), work.height());
    const int x = std::clamp(r.left, work.left, work.right - w), y = std::clamp(r.top, work.top, work.bottom - h);
    return {x, y, x + w, y + h};
}

PixelRect WindowPlacementMath::place_popup(const PixelRect& anchor, int width, int height, const PixelRect& work) {
    int x = anchor.left, y = anchor.bottom;
    if (y + height > work.bottom && anchor.top - height >= work.top) y = anchor.top - height;
    if (x + width > work.right) x = std::max(work.left, anchor.right - width);
    return clamp_into({x, y, x + width, y + height}, work);
}

// ----------------------------------------------------------------------------- placement store
WindowPlacementStore::WindowPlacementStore(std::string file_path) : path_(std::move(file_path)) {
    if (path_.empty()) return;
    std::ifstream in(path_);
    if (!in) return;
    std::stringstream ss; ss << in.rdbuf();
    load(ss.str());
}
bool WindowPlacementStore::try_get(const std::string& key, Entry& out) const {
    auto it = entries_.find(key);
    if (it == entries_.end()) return false;
    out = it->second;
    return true;
}
std::string WindowPlacementStore::serialize() const {
    std::ostringstream o;
    for (const auto& [k, e] : entries_) o << k << '\t' << e.left << '\t' << e.top << '\t' << e.right << '\t' << e.bottom << '\t' << (e.maximized ? 1 : 0) << '\n';
    return o.str();
}
void WindowPlacementStore::load(const std::string& text) {
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {      // a corrupt line is skipped; it must not stop the app starting
        std::istringstream l(line);
        std::string key; Entry e; int m = 0;
        if (std::getline(l, key, '\t') && (l >> e.left >> e.top >> e.right >> e.bottom >> m)) { e.maximized = m != 0; entries_[key] = e; }
    }
}
void WindowPlacementStore::save() const {
    if (path_.empty()) return;
    std::ofstream out(path_, std::ios::trunc);
    if (out) out << serialize();
}
PixelRect WindowPlacementStore::restore(const Entry& e, const PixelRect& work, bool on_any_monitor) {
    const PixelRect r{e.left, e.top, e.right, e.bottom};
    if (r.is_empty()) return WindowPlacementMath::place(800, 600, work, std::nullopt, WindowStartupLocation::CenterScreen, std::nullopt);
    return on_any_monitor ? r : WindowPlacementMath::clamp_into(r, work);
}

// ----------------------------------------------------------------------------- Window
Window* Window::active_window_ = nullptr;
WindowPlacementStore* Window::placement_store = nullptr;

Event<>& Window::active_window_changed() { static Event<> e; return e; }

Window::Window(std::string title, int width, int height, WindowOptions options)
    : options_(std::move(options)), title_(std::move(title)), requested_width_(width), requested_height_(height) {
    set_width(static_cast<float>(width));
    set_height(static_cast<float>(height));
    set_focusable(true);
    overlay_ = add_child(std::make_unique<Visual>());
    overlay_->set_z_index(1000);
    overlay_->set_hit_test_self(false);   // only popups and tooltips placed in it take hits
    input_.mouse_capture.changed.connect([this](Visual* v) { on_capture_changed(v); });
}

Window::~Window() {
    tooltips_.reset();
    clear_children();
    content_ = nullptr;
    overlay_ = nullptr;
    for (Window* w : owned_) w->options_.owner = nullptr;
    if (options_.owner) options_.owner->owned_.erase(std::remove(options_.owner->owned_.begin(), options_.owner->owned_.end(), this), options_.owner->owned_.end());
    if (active_window_ == this) active_window_ = nullptr;
}

IWindowHost& Window::ensure_host() {
    if (!host_) {
        auto* p = PlatformServices::current();
        host_ = p ? p->create_window_host(*this) : create_headless_window_host();
        host_->attach(*this);
    }
    return *host_;
}
IWindowHost& Window::host() { return ensure_host(); }

void Window::set_title(std::string t) { title_ = std::move(t); if (host_) host_->set_title(title_); }

void Window::set_content(std::unique_ptr<Visual> v) {
    if (content_) { remove_child(content_); content_ = nullptr; }
    if (v) content_ = insert_child(0, std::move(v));
}

Size Window::measure_core(Size available) {
    for (auto& c : children()) c->measure(available);
    return available;
}
void Window::arrange_core(const Rect& r) { for (auto& c : children()) c->arrange(r); }

void Window::update_layout() {
    const float w = width(), h = height();
    if (is_nan(w) || is_nan(h) || w <= 0 || h <= 0) return;
    for (int pass = 0; pass < 3 && (!is_measure_valid() || !is_arrange_valid()); ++pass) {
        measure({w, h});
        arrange({0, 0, w, h});
    }
}

namespace {
void render_tree(Visual& v, DrawingContext& dc) {
    if (!v.visible()) return;
    if (v.clip_to_bounds()) dc.push_clip(v.bounds());
    v.render(dc);
    std::vector<Visual*> order;
    for (auto& c : v.children()) order.push_back(c.get());
    std::stable_sort(order.begin(), order.end(), [](Visual* a, Visual* b) { return a->z_index() < b->z_index(); });
    for (Visual* c : order) render_tree(*c, dc);
    if (v.clip_to_bounds()) dc.pop_clip();
}
void tick_tree(Visual& v, double dt) {
    if (!v.visible()) return;
    if (v.wants_tick()) v.tick(dt);
    for (auto& c : v.children()) tick_tree(*c, dt);
}
} // namespace

DisplayList Window::build_display_list() {
    update_layout();
    DisplayList list;
    DrawingContext dc(list);
    render_tree(*this, dc);
    return list;
}

void Window::tick_all(double dt) {
    AnimationScheduler::step(dt);
    tick_tree(*this, dt);
}

void Window::invalidate_window() { if (host_) host_->invalidate(); }

void Window::on_descendant_render_invalidated(Visual& source) {
    if (!host_ || !host_->is_created()) return;
    host_->invalidate(source.bounds().inflate(2, 2));
}

void Window::show() { ensure_host().show(); }
int Window::run_message_loop() { return ensure_host().run_message_loop(); }

void Window::close() {
    if (host_ && host_->is_created()) {
        if (!raise_closing()) return;
        prepare_destroy();
        host_->destroy();
    } else {
        after_destroyed();
        if (!closed_raised_) { closed_raised_ = true; closed.emit(); }
    }
}

bool Window::raise_closing() { CloseArgs a; closing.emit(a); return !a.cancel; }

void Window::prepare_destroy() { save_placement(); if (host_) host_->before_destroy(); }

void Window::notify_destroyed() {
    after_destroyed();
    if (!closed_raised_) { closed_raised_ = true; closed.emit(); }
}

void Window::initialize_dispatcher(std::function<void()> wake) { dispatcher_ = std::make_unique<Dispatcher>(std::move(wake)); }

void Window::set_client_size(int w_px, int h_px) {
    if (w_px <= 0 || h_px <= 0) return; // minimised
    set_width(static_cast<float>(w_px) / dpi_scale_);
    set_height(static_cast<float>(h_px) / dpi_scale_);
    invalidate_measure();
    update_layout();
}

// ---- input sink
bool Window::process_key_down(KeyEventArgs e) {
    dismiss_tooltip();
    update_layout();
    bool handled = input_.process_key(*this, e);
    // A modal dialog closes on an unhandled Esc, as with its caption button (dialog_result stays None).
    if (!handled && e.key == Keys::Escape && modal_ && !e.ctrl && !e.alt && !e.shift) { close(); handled = true; }
    return handled;
}
bool Window::process_key_up(KeyEventArgs e) { update_layout(); return input_.process_key_up(*this, e); }
void Window::process_text(std::string utf8) {
    update_layout();
    TextInputEventArgs e; e.text = std::move(utf8);
    input_.process_text(*this, e);
}
void Window::process_composition(const std::string& utf8) {
    TextInputEventArgs e; e.text = utf8; e.is_composition = true;
    text_composition.emit(e);
    input_.process_text(*this, e);
}
void Window::process_pointer_pressed(PointerEventArgs e) {
    update_layout();
    const bool any_button = e.button == PointerButton::Left || e.button == PointerButton::Right || e.button == PointerButton::Middle;
    if (e.kind == PointerKind::Mouse && any_button && !owned_.empty()) dismiss_popups(); // button down outside the popups
    dismiss_tooltip();
    input_.process_pointer_pressed(*this, e);
}
void Window::process_pointer_moved(PointerEventArgs e) { update_layout(); input_.process_pointer_moved(*this, e); update_tooltip(e); }
void Window::process_pointer_released(PointerEventArgs e) { update_layout(); input_.process_pointer_released(*this, e); }
void Window::process_pointer_wheel(PointerEventArgs e) { update_layout(); dismiss_tooltip(); input_.process_pointer_wheel(*this, e); }
void Window::process_pointer_leave() { dismiss_tooltip(true); input_.process_pointer_leave(); }

void Window::update_tooltip(const PointerEventArgs& e) {
    if (options_.kind == WindowKind::Popup && !tooltips_ && !input_.hovered()) return;
    if (!tooltips_) tooltips_ = std::make_unique<ToolTipPresenter>([this] { return OverlayManager::get_or_create(*this); });
    static_cast<ToolTipPresenter*>(tooltips_.get())->on_pointer_moved(input_.hovered(), e.position, e.buttons);
}

void Window::dismiss_tooltip(bool left_window) {
    if (tooltips_) static_cast<ToolTipPresenter*>(tooltips_.get())->on_pointer_activity_dismiss(left_window);
}

void Window::on_capture_changed(Visual* v) { if (host_) host_->set_pointer_capture(v != nullptr); }
std::shared_ptr<Cursor> Window::resolve_custom_cursor(Point dips) { return override_cursor ? nullptr : input_.resolve_custom_cursor(*this, dips); }
StandardCursor Window::resolve_cursor(Point dips) { return override_cursor ? *override_cursor : input_.resolve_cursor(*this, dips); }
Point Window::cursor_position() { return host_ && host_->is_created() ? host_->cursor_position() : input_.last_pointer_position(); }

// ---- files
void Window::set_accepts_files(bool v) { if (accepts_files_ == v) return; accepts_files_ = v; if (host_) host_->set_accepts_files(v); }
bool Window::raise_files_dropped(std::vector<std::string> files, Point position) {
    FileDropArgs a{std::move(files), position, false};
    files_dropped.emit(a);
    return a.handled;
}

// ---- ownership / activation / popups / dialogs
void Window::set_dialog_result(DialogResult r) { dialog_result_ = r; if (modal_ && r != DialogResult::None) close(); }

void Window::notify_activated(bool active) {
    if (active_ == active) return;
    active_ = active ? true : false;
    if (active) { active_window_ = this; active_window_changed().emit(); activated.emit(); }
    else {
        if (active_window_ == this) { active_window_ = nullptr; active_window_changed().emit(); }
        deactivated.emit();
        dismiss_popups();
    }
}

void Window::dismiss_popups(Window* except) {
    const auto copy = owned_;
    for (Window* w : copy)
        if (w->options_.kind == WindowKind::Popup && w->options_.light_dismiss && w != except) w->close();
}

std::unique_ptr<Window> Window::show_popup(std::unique_ptr<Visual> content, const Rect& anchor_dips, float width_dips, float height_dips) {
    WindowOptions o; o.kind = WindowKind::Popup; o.owner = this; o.startup_location = WindowStartupLocation::Manual;
    auto popup = std::make_unique<Window>("", static_cast<int>(std::ceil(width_dips)), static_cast<int>(std::ceil(height_dips)), std::move(o));
    popup->set_content(std::move(content));
    const PixelRect anchor = screen_rect_of(anchor_dips);
    const PixelRect work = PlatformServices::screens().work_area_for(handle(), anchor);
    const PixelRect r = WindowPlacementMath::place_popup(anchor, static_cast<int>(std::ceil(width_dips * dpi_scale_)),
                                                         static_cast<int>(std::ceil(height_dips * dpi_scale_)), work);
    popup->options().position = std::make_pair(r.left, r.top);
    popup->show();
    return popup;
}

DialogResult Window::show_dialog(Window& owner) {
    if (!options_.owner) options_.owner = &owner;
    modal_ = true; modal_done_ = false;
    ensure_host().show_modal(owner);
    modal_ = false;
    return dialog_result_;
}

// ---- screen geometry
std::pair<int, int> Window::point_to_screen(Point d) {
    if (host_) return host_->point_to_screen(d);
    return {static_cast<int>(std::lround(d.x * dpi_scale_)), static_cast<int>(std::lround(d.y * dpi_scale_))};
}
PixelRect Window::screen_rect_of(const Rect& r) {
    const auto a = point_to_screen({r.x, r.y}), b = point_to_screen({r.right(), r.bottom()});
    return {a.first, a.second, b.first, b.second};
}

PixelRect Window::compute_initial_frame(float scale) {
    const int w = static_cast<int>(std::lround(requested_width_ * scale)), h = static_cast<int>(std::lround(requested_height_ * scale));
    std::optional<PixelRect> owner_rect;
    if (options_.owner) { auto b = options_.owner->screen_bounds(); if (!b.is_empty()) owner_rect = b; }
    auto& screens = PlatformServices::screens();
    const PixelRect work = screens.work_area_for(options_.owner ? options_.owner->handle() : 0, owner_rect);
    WindowPlacementStore::Entry saved;
    if (options_.placement_key && placement_store && placement_store->try_get(*options_.placement_key, saved))
        return WindowPlacementStore::restore(saved, work, screens.is_on_any_monitor({saved.left, saved.top, saved.right, saved.bottom}));
    auto loc = options_.startup_location;
    if (loc == WindowStartupLocation::Default && options_.kind == WindowKind::Dialog && options_.owner) loc = WindowStartupLocation::CenterOwner;
    return WindowPlacementMath::place(w, h, work, owner_rect, loc, options_.position);
}

bool Window::start_maximized() const {
    WindowPlacementStore::Entry e;
    return options_.placement_key && placement_store && placement_store->try_get(*options_.placement_key, e) && e.maximized;
}

void Window::register_with_owner() {
    if (auto* o = options_.owner; o && std::find(o->owned_.begin(), o->owned_.end(), this) == o->owned_.end()) o->owned_.push_back(this);
}

void Window::save_placement() {
    if (!options_.placement_key || !placement_store || !host_ || !host_->is_created()) return;
    PixelRect normal; bool maximized = false;
    if (!host_->try_get_placement(normal, maximized)) return;
    placement_store->set(*options_.placement_key, {normal.left, normal.top, normal.right, normal.bottom, maximized});
    placement_store->save();
}

void Window::after_destroyed() {
    modal_done_ = true;
    if (options_.owner) { auto& v = options_.owner->owned_; v.erase(std::remove(v.begin(), v.end(), this), v.end()); }
    if (active_window_ == this) { active_window_ = nullptr; active_window_changed().emit(); }
}

bool Window::should_quit_after_close(const Window& closing, ShutdownMode mode, const Window* main, const std::vector<const Window*>& still_open) {
    if (closing.options_.kind != WindowKind::Normal || closing.modal_) return false;
    if (mode == ShutdownMode::OnMainWindowClose) return main == nullptr || main == &closing;
    return std::none_of(still_open.begin(), still_open.end(), [&](const Window* w) { return w != &closing && w->options_.kind == WindowKind::Normal; });
}

// ----------------------------------------------------------------------------- Application
Application& Application::current() { static Application a; return a; }

int Application::run(Window& main) {
    current().main_window = &main;
    main.show();
    return main.run_message_loop();
}

} // namespace iui
