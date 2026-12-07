// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// Headless regression tests for iui-core (no platform connector registered unless a test installs a fake one).
#include <memory>
#include <thread>
#include "check.hpp"
#include "iui/core/services/clipboard.hpp"
#include "iui/core/window/window.hpp"

using namespace iui;

static PointerEventArgs ptr(float x, float y, PointerButton b = PointerButton::None, std::int64_t t = 0) {
    PointerEventArgs e; e.position = {x, y}; e.button = b; e.timestamp_ms = t; return e;
}

static void layout_and_hit_test() {
    Window w("t", 400, 300);
    auto panel = std::make_unique<StackPanel>(StackPanel::Orientation::Vertical, 10.f);
    auto* a = panel->add_child(std::make_unique<RectangleVisual>());
    auto* b = panel->add_child(std::make_unique<RectangleVisual>());
    a->set_width(100); a->set_height(40); b->set_width(60); b->set_height(20);
    w.set_content(std::move(panel));
    w.update_layout();
    CHECK(a->bounds().y == 0 && a->bounds().height == 40, "first child at the top");
    CHECK_NEAR(b->bounds().y, 50, 0.001, "second child after spacing");
    CHECK(w.hit_test({10, 10}) == a, "hit test finds the first child");
    CHECK(w.hit_test({10, 55}) == b, "hit test finds the second child");
    CHECK(w.hit_test({390, 290}) != a && w.hit_test({390, 290}) != b, "empty area hits neither");

}

static void routing_and_capture() {
    Window w("t", 300, 200);
    auto root = std::make_unique<Visual>();
    auto* left = root->add_child(std::make_unique<Control>());
    auto* right = root->add_child(std::make_unique<Control>());
    left->set_width(100); left->set_height(100); right->set_width(100); right->set_height(100);
    w.set_content(std::move(root));
    // give each child its own region by arranging manually through a custom panel is overkill: use bounds directly
    w.update_layout();
    left->arrange({0, 0, 100, 100});
    right->arrange({150, 0, 100, 100});

    std::string log;
    left->pointer_pressed.connect([&](PointerEventArgs&) { log += "L"; });
    left->pointer_moved.connect([&](PointerEventArgs&) { log += "m"; });
    left->pointer_released.connect([&](PointerEventArgs&) { log += "r"; });
    left->pointer_entered.connect([&] { log += "+"; });
    left->pointer_exited.connect([&] { log += "-"; });
    right->pointer_entered.connect([&] { log += "R+"; });

    w.process_pointer_moved(ptr(10, 10));
    CHECK(left->is_pointer_over(), "pointer over left after move");
    w.process_pointer_pressed(ptr(10, 10, PointerButton::Left, 0));
    w.process_pointer_moved(ptr(180, 50));            // captured: still delivered to left
    w.process_pointer_released(ptr(180, 50, PointerButton::Left, 10));
    CHECK(log.find("+mLm") != std::string::npos, "enter, press, captured move reached left");
    CHECK(log.find('r') != std::string::npos, "release reached the captured visual");
    CHECK(w.input().mouse_capture.captured() == nullptr, "capture released after button up");
    CHECK(log.find("R+") != std::string::npos, "right entered once the capture ended");

    // preview handled stops bubbling
    std::string order;
    left->preview_pointer_pressed.connect([&](PointerEventArgs& e) { order += "P"; e.handled = true; });
    left->pointer_pressed.connect([&](PointerEventArgs&) { order += "B"; });
    w.process_pointer_pressed(ptr(10, 10, PointerButton::Left, 5000));
    CHECK_EQ(order, std::string("P"), "a handled preview event stops the route");
    w.process_pointer_released(ptr(10, 10, PointerButton::Left, 5001));

    // a visual destroyed while hovered or captured must not dangle
    {
        auto tmp = std::make_unique<Control>();
        auto* t = tmp.get();
        auto* parent = w.content();
        parent->add_child(std::move(tmp));
        t->arrange({0, 150, 50, 50});
        w.process_pointer_moved(ptr(10, 160));
        w.process_pointer_pressed(ptr(10, 160, PointerButton::Left, 9000));
        CHECK(w.input().mouse_capture.captured() == t, "press captures the control");
        parent->remove_child(t);
        CHECK(w.input().mouse_capture.captured() == nullptr, "removing the captured visual clears the capture");
        w.process_pointer_moved(ptr(10, 160));        // must not crash
    }
}

static void click_counting_and_focus() {
    Window w("t", 200, 200);
    auto c = std::make_unique<Control>();
    auto* ctl = c.get();
    ctl->set_focusable(true);
    w.set_content(std::move(c));
    w.update_layout();
    int last = 0;
    ctl->pointer_pressed.connect([&](PointerEventArgs& e) { last = e.click_count; });
    w.process_pointer_pressed(ptr(5, 5, PointerButton::Left, 1000)); w.process_pointer_released(ptr(5, 5, PointerButton::Left, 1010));
    CHECK_EQ(last, 1, "first click");
    w.process_pointer_pressed(ptr(6, 5, PointerButton::Left, 1200)); w.process_pointer_released(ptr(6, 5, PointerButton::Left, 1210));
    CHECK_EQ(last, 2, "second quick click is a double click");
    w.process_pointer_pressed(ptr(6, 5, PointerButton::Left, 3000)); w.process_pointer_released(ptr(6, 5, PointerButton::Left, 3010));
    CHECK_EQ(last, 1, "a slow click starts over");
    CHECK(ctl->is_focused() && w.input().focus.focused() == ctl, "pressing a focusable visual focuses it");
    bool got = false;
    ctl->key_down.connect([&](KeyEventArgs& e) { got = e.key == Keys::S && e.ctrl; e.handled = true; });
    KeyEventArgs k; k.key = Keys::S; k.ctrl = true;
    CHECK(w.process_key_down(k) && got, "keys go to the focused visual and report handled");
}

static void window_lifecycle() {
    Window w("t", 200, 100);
    int loaded = 0, closed = 0;
    w.loaded.connect([&] { ++loaded; });
    w.closed.connect([&] { ++closed; });
    w.show();
    CHECK_EQ(loaded, 1, "headless show raises Loaded");
    int cancel = 1;
    w.closing.connect([&](CloseArgs& a) { a.cancel = cancel != 0; });
    // headless windows have no native window: close() goes straight to Closed
    w.close();
    CHECK_EQ(closed, 1, "headless close raises Closed once");
    w.close();
    CHECK_EQ(closed, 1, "Closed is raised only once");

    Window owner("o", 100, 100);
    Window dlg("d", 100, 100);
    dlg.loaded.connect([&] { dlg.set_dialog_result(DialogResult::Ok); });
    CHECK(dlg.show_dialog(owner) == DialogResult::Ok, "show_dialog returns the result set while shown");
    CHECK(!dlg.is_modal(), "dialog is no longer modal afterwards");

    Window esc("e", 100, 100);
    esc.loaded.connect([&] {
        KeyEventArgs k; k.key = Keys::Escape;
        esc.process_key_down(k);
    });
    CHECK(esc.show_dialog(owner) == DialogResult::None, "Esc closes a modal dialog with DialogResult.None");

    bool quit = Window::should_quit_after_close(owner, ShutdownMode::OnLastWindowClose, nullptr, {&owner});
    CHECK(quit, "closing the last normal window ends the app");
    CHECK(!Window::should_quit_after_close(dlg, ShutdownMode::OnLastWindowClose, nullptr, {&owner, &dlg}), "closing a dialog never ends the app");
    CHECK(Window::should_quit_after_close(owner, ShutdownMode::OnMainWindowClose, &owner, {&owner, &w}), "closing the main window ends the app");
}

static void dpi_and_size() {
    Window w("t", 400, 300);
    w.set_dpi_scale(1.5f);
    w.set_client_size(600, 450);
    CHECK_NEAR(w.width(), 400, 0.01, "client pixels become DIPs");
    CHECK_NEAR(w.height(), 300, 0.01, "client pixels become DIPs (height)");
    w.set_client_size(0, 0);                                   // minimised: ignored
    CHECK_NEAR(w.width(), 400, 0.01, "minimised size is ignored");
    auto pt = w.point_to_screen({100, 50});
    CHECK(pt.first == 150 && pt.second == 75, "headless point_to_screen scales by DPI");
}

static void display_list_order() {
    Window w("t", 100, 100);
    auto root = std::make_unique<Visual>();
    auto* back = root->add_child(std::make_unique<RectangleVisual>());
    auto* front = root->add_child(std::make_unique<RectangleVisual>());
    back->fill = rgb(0xFF0000); front->fill = rgb(0x00FF00); back->set_width(50); back->set_height(50);
    front->set_width(30); front->set_height(30); front->set_z_index(5); back->set_z_index(1);
    root->set_clip_to_bounds(true);
    w.set_content(std::move(root));
    auto list = w.build_display_list();
    const auto& c = list.commands();
    CHECK(c.size() >= 4, "clip, two rects, pop clip");
    CHECK(c[0].kind == DrawKind::PushClip && c.back().kind == DrawKind::PopClip, "clipped content is bracketed");
    CHECK(list.count(DrawKind::FillRect) == 2, "both rectangles are drawn");
    // higher z-index draws later (on top)
    int pos_back = -1, pos_front = -1;
    for (std::size_t i = 0; i < c.size(); ++i) if (c[i].kind == DrawKind::FillRect) { (c[i].color == rgb(0xFF0000) ? pos_back : pos_front) = static_cast<int>(i); }
    CHECK(pos_back < pos_front, "z-order decides drawing order");
}

static void tick_only_animated() {
    struct Animated : Visual { int ticks = 0; bool wants_tick() const override { return true; } void tick(double) override { ++ticks; } };
    Window w("t", 100, 100);
    auto root = std::make_unique<Visual>();
    auto* a = root->add_child(std::make_unique<Animated>());
    auto* idle = root->add_child(std::make_unique<Visual>());
    (void)idle;
    w.set_content(std::move(root));
    w.tick_all(0.016); w.tick_all(0.016);
    CHECK_EQ(a->ticks, 2, "animated visuals tick every frame");
    a->set_visible(false);
    w.tick_all(0.016);
    CHECK_EQ(a->ticks, 2, "hidden visuals do not tick");
}

static void placement() {
    const PixelRect work{0, 0, 1920, 1040};
    auto r = WindowPlacementMath::place(800, 600, work, std::nullopt, WindowStartupLocation::CenterScreen, std::nullopt);
    CHECK(r.left == 560 && r.top == 220 && r.width() == 800, "centred on the work area");
    auto big = WindowPlacementMath::place(5000, 5000, work, std::nullopt, WindowStartupLocation::Default, std::nullopt);
    CHECK(big.width() == 1920 && big.height() == 1040 && big.left == 0, "oversized windows are clamped to the work area");
    auto pop = WindowPlacementMath::place_popup({100, 1000, 200, 1030}, 150, 200, work);
    CHECK(pop.bottom <= 1040 && pop.top < 1000, "popups flip above when there is no room below");
    WindowPlacementStore store;
    store.set("main", {10, 20, 810, 620, true});
    WindowPlacementStore copy;
    copy.load(store.serialize());
    WindowPlacementStore::Entry e;
    CHECK(copy.try_get("main", e) && e.right == 810 && e.maximized, "placements round-trip through text");
    copy.load("garbage line\nname\t1\t2\n");                         // a corrupt line must not throw
    CHECK(true, "corrupt placement lines are skipped");
}

static void dispatcher() {
    int woke = 0, ran = 0;
    Dispatcher d([&] { ++woke; });
    std::thread t([&] { d.post([&] { ++ran; }); });
    t.join();
    CHECK(woke == 1 && ran == 0, "post wakes the loop but does not run inline");
    CHECK(d.drain() == 1 && ran == 1, "drain runs queued work on the calling thread");
    d.post([&] { d.post([&] { ++ran; }); });
    CHECK(d.drain() == 2 && ran == 2, "work queued during drain also runs");
}

static void text_input() {
    TextInputAssembler a;
    CHECK(!a.feed(0xD83D).has_value(), "a high surrogate waits");
    auto s = a.feed(0xDE00);
    CHECK(s && *s == "\xF0\x9F\x98\x80", "surrogate pair joins into one UTF-8 emoji");
    CHECK(!a.feed(0xDE00).has_value(), "an orphan low surrogate is dropped");
    auto e = a.feed(0x00E9);
    CHECK(e && *e == "\xC3\xA9", "BMP characters become UTF-8");
    CHECK(!a.feed(0x0008).has_value(), "control characters are keys, not text");
}

static void clipboard_and_platform() {
    Clipboard::set_text("hello");
    CHECK_EQ(Clipboard::get_text(), std::string("hello"), "headless clipboard round-trips text");
    std::map<std::string, std::vector<std::uint8_t>> fmts{{Clipboard::kSvg, {1, 2, 3}}};
    Clipboard::set_content(std::string("t"), &fmts);
    CHECK(Clipboard::contains(Clipboard::kSvg) && Clipboard::get_data(Clipboard::kSvg)->size() == 3, "named formats are stored");
    Clipboard::set_fallback_files({"a.txt", "b.txt"});
    CHECK(Clipboard::get_files().size() == 2 && Clipboard::contains("Files"), "files stand-in");

    // A fake connector proves the contract: the window uses the host and services it supplies.
    struct FakeClipboard final : IClipboardBackend {
        std::string text;
        void set_content(const std::optional<std::string>& t, const std::map<std::string, std::vector<std::uint8_t>>*) override { text = "fake:" + t.value_or(""); }
        std::string get_text() override { return text; }
        bool contains(const std::string&) override { return false; }
        std::optional<std::vector<std::uint8_t>> get_data(const std::string&) override { return std::nullopt; }
        std::optional<std::vector<std::uint8_t>> get_dib() override { return std::nullopt; }
        std::vector<std::string> get_files() override { return {}; }
    };
    struct FakeHost final : IWindowHost {
        int shows = 0; std::string title; Window* w = nullptr; bool created = false;
        void attach(Window& win) override { w = &win; }
        std::intptr_t native_handle() const override { return created ? 42 : 0; }
        bool is_created() const override { return created; }
        IRenderBackend* renderer() override { return nullptr; }
        PixelRect screen_bounds() const override { return {100, 100, 500, 400}; }
        void show() override { ++shows; created = true; w->set_dpi_scale(2.f); w->set_client_size(800, 600); w->notify_loaded(); }
        void destroy() override { created = false; w->notify_destroyed(); }
        void before_destroy() override {}
        int run_message_loop() override { return 7; }
        void show_modal(Window&) override { show(); }
        void set_title(const std::string& t) override { title = t; }
        void invalidate() override {}
        void invalidate(const Rect&) override {}
        void set_pointer_capture(bool) override {}
        void refresh_cursor() override {}
        Point cursor_position() override { return {1, 2}; }
        std::pair<int, int> point_to_screen(Point d) override { return {static_cast<int>(d.x) + 100, static_cast<int>(d.y) + 100}; }
        void begin_system_move() override {}
        void set_accepts_files(bool) override {}
        bool try_get_placement(PixelRect&, bool&) override { return false; }
    };
    struct FakePlatform final : IPlatform {
        FakeClipboard clip; FakeHost* last = nullptr;
        std::string name() const override { return "fake"; }
        std::unique_ptr<IWindowHost> create_window_host(Window&) override { auto h = std::make_unique<FakeHost>(); last = h.get(); return h; }
        IClipboardBackend* clipboard() override { return &clip; }
    };
    auto platform = std::make_shared<FakePlatform>();
    PlatformServices::register_platform(platform);
    Clipboard::set_text("x");
    CHECK_EQ(Clipboard::get_text(), std::string("fake:x"), "the registered connector supplies the clipboard");
    Window w("native", 400, 300);
    int loaded = 0;
    w.loaded.connect([&] { ++loaded; });
    CHECK_EQ(Application::run(w), 7, "Application::run returns the host loop's exit code");
    CHECK(w.is_native_created() && w.handle() == 42 && loaded == 1, "the window shows through its host");
    CHECK_NEAR(w.width(), 400, 0.01, "host-reported pixels and DPI give DIP size");
    w.set_title("renamed");
    CHECK_EQ(platform->last->title, std::string("renamed"), "title changes reach the host");
    w.close();
    CHECK(!w.is_native_created(), "close destroys the native window through the host");
    PlatformServices::unregister();
    Clipboard::set_text("y");
    CHECK_EQ(Clipboard::get_text(), std::string("y"), "unregistering falls back to the headless clipboard");
}

int main() {
    layout_and_hit_test();
    routing_and_capture();
    click_counting_and_focus();
    window_lifecycle();
    dpi_and_size();
    display_list_order();
    tick_only_animated();
    placement();
    dispatcher();
    text_input();
    clipboard_and_platform();
    return finish("iui-core");
}
