// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// Comprehensive tests for Waves 0-5 core modules: base/json, property/inheritance, text_layout,
// layout panels, animation/composition, binding, commands/shortcuts/workspaces, rendering/icons/renderers,
// styling/theme/templates, and docking model+view.
#include "check.hpp"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "iui/core/animation/composition/composition.hpp"
#include "iui/core/animation/timeline/timeline.hpp"
#include "iui/core/base/framework_info.hpp"
#include "iui/core/base/geometry.hpp"
#include "iui/core/base/json.hpp"
#include "iui/core/binding/binding.hpp"
#include "iui/core/commands/core/commands.hpp"
#include "iui/core/commands/workspace/workspace.hpp"
#include "iui/core/controls/basic/basic.hpp"
#include "iui/core/docking/model/dock_model.hpp"
#include "iui/core/docking/view/dock_view.hpp"
#include "iui/core/input/cursor/cursor.hpp"
#include "iui/core/input/navigation/navigation.hpp"
#include "iui/core/layout/panels/panels.hpp"
#include "iui/core/layout/text_layout/text_layout.hpp"
#include "iui/core/property/property.hpp"
#include "iui/core/rendering/drawing/drawing.hpp"
#include "iui/core/rendering/icons/icons.hpp"
#include "iui/core/rendering/renderers/renderers.hpp"
#include "iui/core/services/service_provider.hpp"
#include "iui/core/styling/templates/templates.hpp"
#include "iui/core/styling/theme/theme.hpp"
#include "iui/core/visual/visual.hpp"
#include "iui/core/window/window.hpp"

using namespace iui;

namespace {

void test_base_and_json() {
    CHECK(!FrameworkInfo::kName.empty(), "FrameworkInfo name");
    Matrix rot = Matrix::rotation(3.14159265f * 0.5f);
    Point p = rot.transform({1.f, 0.f});
    CHECK_NEAR(p.x, 0.f, 1e-4, "rotation x");
    CHECK_NEAR(p.y, 1.f, 1e-4, "rotation y");
    Matrix m = Matrix::scaling(2.f, 4.f);
    Matrix inv;
    CHECK(m.try_invert(inv), "scale invertible");
    CHECK_NEAR(inv.m11, 0.5f, 1e-5, "inverse m11");
    CHECK_NEAR(inv.m22, 0.25f, 1e-5, "inverse m22");

    // JSON round-trip
    JsonValue obj = JsonValue::object();
    obj["name"] = JsonValue("iUI \"Pro\"\nLine2");
    obj["ver"] = JsonValue(2.0);
    obj["ok"] = JsonValue(true);
    obj["empty"] = JsonValue(nullptr);
    JsonValue arr = JsonValue::array();
    arr.push_back(JsonValue(1.0));
    arr.push_back(JsonValue("two"));
    obj["items"] = arr;
    std::string text = obj.dump();
    auto parsed = JsonValue::parse(text);
    CHECK(parsed.has_value(), "json parses back");
    CHECK((*parsed)["name"].as_string() == "iUI \"Pro\"\nLine2", "json string escape round-trip");
    CHECK_NEAR((*parsed)["ver"].as_double(), 2.0, 1e-9, "json number");
    CHECK((*parsed)["ok"].as_bool() == true, "json bool");
    CHECK((*parsed)["empty"].is_null(), "json null");
    CHECK((*parsed)["items"].as_array().size() == 2 && (*parsed)["items"].as_array()[1].as_string() == "two", "json array");
    CHECK(!JsonValue::parse("{bad json").has_value(), "invalid json rejected");
}

void test_properties_and_visual_tree() {
    // DependencyProperty inheritance + coercion + ancestor cycle protection
    auto parent = std::make_unique<StackPanel>();
    auto* child = parent->add_child(std::make_unique<TextVisual>("hello"));
    parent->set_value(Visual::font_size_property(), 18.0f);
    CHECK_NEAR(child->font_size(), 18.0f, 1e-5, "inherited font_size propagates to child");
    child->set_font_size(24.0f);
    CHECK_NEAR(child->font_size(), 24.0f, 1e-5, "local value overrides inherited");
    child->clear_value(Visual::font_size_property().get());
    CHECK_NEAR(child->font_size(), 18.0f, 1e-5, "clearing local value restores inherited");

    CHECK(parent->is_ancestor_of(child), "is_ancestor_of true for descendant");
    CHECK(!child->is_ancestor_of(parent.get()), "is_ancestor_of false for ancestor");

    // Invalidation rules (Wave 2)
    Window w("inv", 400, 300);
    auto panel = std::make_unique<StackPanel>();
    auto* txt = panel->add_child(std::make_unique<TextVisual>("a"));
    auto* rect = panel->add_child(std::make_unique<RectangleVisual>());
    rect->set_width(10.f); rect->set_height(10.f);
    w.set_content(std::move(panel));
    w.set_client_size(400, 300);
    w.update_layout();
    CHECK(w.is_measure_valid(), "layout valid after first pass");
    txt->set_text("longer text");
    CHECK(!w.is_measure_valid(), "changing text invalidates measure");
    w.update_layout();
    txt->set_text("longer text");
    CHECK(w.is_measure_valid(), "setting identical text does not invalidate measure");
    rect->set_visibility(Visibility::Collapsed);
    CHECK(!w.is_measure_valid(), "Collapsed invalidates layout");
}

class FixedTestMeasurer final : public ITextMeasurer {
public:
    std::string name() const override { return "fixed"; }
    float width(std::string_view utf8, const TextStyle&) const override {
        float w = 0.f;
        for (char c : utf8) w += (c == 'W' ? 20.f : 10.f);
        return w;
    }
    FontMetrics metrics(const TextStyle&) const override { return {16.f, 4.f, 20.f}; }
    std::vector<float> caret_stops(std::string_view utf8, const TextStyle&) const override {
        std::vector<float> s(utf8.size() + 1, 0.f);
        for (std::size_t i = 0; i < utf8.size(); ++i) s[i + 1] = s[i] + (utf8[i] == 'W' ? 20.f : 10.f);
        return s;
    }
};

void test_text_layout() {
    auto prev = TextMeasurement::current().metrics({});
    (void)prev;
    auto fm = std::make_shared<FixedTestMeasurer>();
    TextMeasurement::set_current(fm);
    TextLayoutOptions opts;
    opts.wrap = true;
    opts.font_size = 14.f;

    auto layout = TextLayoutEngine::layout("aaa bbb ccc", opts, {75.f, 200.f});
    CHECK(layout.lines().size() == 2, "wraps where measured width exceeds box");
    CHECK_NEAR(layout.lines()[1].y, 20.f, 1e-4, "second line y = line height");

    auto exact = TextLayoutEngine::layout("aaaaa", opts, {50.f, 100.f});
    CHECK(exact.lines().size() == 1, "exact width does not wrap");

    TextLayoutOptions nowrap = opts;
    nowrap.wrap = false;
    CHECK(TextLayoutEngine::layout("aaa bbb ccc", nowrap, {30.f, 100.f}).lines().size() == 1, "wrap=false never wraps");

    auto aWa = TextLayoutEngine::layout("aWa", opts, {500.f, 100.f});
    CHECK_NEAR(aWa.get_caret(0).x, 0.f, 1e-4, "caret 0");
    CHECK_NEAR(aWa.get_caret(1).x, 10.f, 1e-4, "caret 1");
    CHECK_NEAR(aWa.get_caret(2).x, 30.f, 1e-4, "caret 2 after W");
    CHECK_NEAR(aWa.get_caret(3).x, 40.f, 1e-4, "caret 3");
    CHECK(aWa.hit_test(28.f, 5.f) == 2 && aWa.hit_test(12.f, 5.f) == 1, "hit test nearest stop");
    auto sel = aWa.get_selection_rects({1, 1});
    CHECK(sel.size() == 1 && std::abs(sel[0].x - 10.f) < 1e-3f && std::abs(sel[0].width - 20.f) < 1e-3f, "selection rect covers W");

    TextLayoutOptions centered = opts;
    centered.alignment = TextAlignment::Center;
    auto cen = TextLayoutEngine::layout("ab", centered, {100.f, 40.f});
    CHECK_NEAR(cen.get_caret(0).x, 40.f, 1e-4, "centered caret includes alignment offset");

    // Restore default estimated measurer
    TextMeasurement::set_current(std::make_shared<EstimatedTextMeasurer>());
    auto stops = TextMeasurement::caret_stops("a\xF0\x9F\x98\x80" "b", TextStyle{"Segoe UI", 14.f});
    CHECK(stops.size() == 7 && stops[2] == stops[1] && stops[3] == stops[1] && stops[4] == stops[1] && stops[5] > stops[1],
          "UTF-8 multi-byte emoji keeps continuation bytes at one caret stop");
}

void test_layout_panels() {
    // Grid: 3 auto bars + star workspace + collapsed strip + status bar (Wave 2 regression)
    Grid root;
    root.row_definitions = {GridLength::auto_size(), GridLength::auto_size(), GridLength::auto_size(),
                            GridLength::star(), GridLength::auto_size(), GridLength::auto_size()};
    for (int i = 0; i < 3; ++i) {
        auto b = std::make_unique<Border>(); b->set_height(30.f);
        Grid::set_row(*b, i);
        root.add_child(std::move(b));
    }
    auto* ws = root.add_child(std::make_unique<Border>());
    Grid::set_row(*ws, 3);
    auto* strip = root.add_child(std::make_unique<Border>());
    strip->set_height(24.f); strip->set_visibility(Visibility::Collapsed);
    Grid::set_row(*strip, 4);
    auto* status = root.add_child(std::make_unique<Border>());
    status->set_height(23.f);
    Grid::set_row(*status, 5);
    root.measure({800.f, 600.f});
    root.arrange({0.f, 0.f, 800.f, 600.f});
    CHECK_NEAR(status->bounds().y, 577.f, 0.1, "status bar pinned to bottom");
    CHECK_NEAR(ws->bounds().height, 487.f, 0.1, "workspace fills remaining space");

    // DockPanel
    DockPanel dp;
    auto* left = dp.add_child(std::make_unique<Border>()); left->set_width(100.f); DockPanel::set_dock(*left, Dock::Left);
    auto* top = dp.add_child(std::make_unique<Border>()); top->set_height(40.f); DockPanel::set_dock(*top, Dock::Top);
    auto* fill = dp.add_child(std::make_unique<Border>());
    dp.measure({500.f, 300.f}); dp.arrange({0.f, 0.f, 500.f, 300.f});
    CHECK_NEAR(fill->bounds().x, 100.f, 0.1, "DockPanel fill x after left");
    CHECK_NEAR(fill->bounds().y, 40.f, 0.1, "DockPanel fill y after top");
    CHECK_NEAR(fill->bounds().width, 400.f, 0.1, "DockPanel fill width");
    CHECK_NEAR(fill->bounds().height, 260.f, 0.1, "DockPanel fill height");

    // WrapPanel
    WrapPanel wp;
    for (int i = 0; i < 4; ++i) {
        auto b = std::make_unique<Border>(); b->set_width(60.f); b->set_height(20.f);
        wp.add_child(std::move(b));
    }
    wp.measure({130.f, 200.f}); wp.arrange({0.f, 0.f, 130.f, 200.f});
    CHECK_NEAR(wp.children()[2]->bounds().y, 20.f, 0.1, "WrapPanel wraps 3rd item to second row");

    // Canvas
    Canvas cv;
    auto* c = cv.add_child(std::make_unique<Border>());
    c->set_width(50.f); c->set_height(30.f);
    Canvas::set_left(*c, 25.f); Canvas::set_top(*c, 40.f);
    cv.measure({200.f, 200.f}); cv.arrange({10.f, 10.f, 200.f, 200.f});
    CHECK_NEAR(c->bounds().x, 35.f, 0.1, "Canvas left positioning");
    CHECK_NEAR(c->bounds().y, 50.f, 0.1, "Canvas top positioning");
}

void test_animation_and_composition() {
    FloatAnimation anim;
    anim.from = 0.f; anim.to = 100.f;
    anim.timeline->duration_seconds = 1.0;
    float latest = -1.f;
    bool done = false;
    anim.value_changed.connect([&](float v) { latest = v; });
    anim.completed.connect([&]() { done = true; });
    auto clock = anim.start();
    AnimationScheduler::step(0.5);
    CHECK_NEAR(latest, 50.f, 1.0, "FloatAnimation midpoint");
    CHECK(!done, "not completed at midpoint");
    AnimationScheduler::step(0.6);
    CHECK_NEAR(latest, 100.f, 1e-3, "FloatAnimation end value");
    CHECK(done, "FloatAnimation completed");

    // UITimer
    bool fired = false;
    UITimer timer;
    timer.start(200, [&]() { fired = true; });
    AnimationScheduler::step(0.1);
    CHECK(!fired, "UITimer waits");
    AnimationScheduler::step(0.15);
    CHECK(fired, "UITimer fires on scheduler step");

    // Composition
    Border target;
    CompositionVisual cv(target);
    cv.set_expression(CompositionProperty::Opacity, {[]() { return 0.5f; }});
    cv.start();
    CompositionScheduler::pulse();
    CHECK_NEAR(target.opacity(), 0.5f, 1e-5, "CompositionVisual expression updates target opacity");
    cv.stop();
}

class ObservableCounter final : public INotifyPropertyChanged {
public:
    int count() const { return count_; }
    void set_count(int v) {
        if (count_ == v) return;
        count_ = v;
        notify_property_changed("Count");
    }
private:
    int count_ = 0;
};

void test_binding() {
    ObservableCounter model;
    int target_val = 0;
    Binding b;
    b.source = &model;
    b.path = "Count";
    b.mode = BindingMode::TwoWay;
    b.getter = [&]() -> std::any { return model.count(); };
    b.setter = [&](const std::any& v) { model.set_count(std::any_cast<int>(v)); };
    auto expr = BindingOperations::set_binding(
        b,
        [&]() -> std::any { return target_val; },
        [&](const std::any& v) { target_val = std::any_cast<int>(v); });
    model.set_count(42);
    CHECK_EQ(target_val, 42, "OneWay/TwoWay binding updates target on property changed");
    target_val = 99;
    expr->update_source();
    CHECK_EQ(model.count(), 99, "TwoWay binding pushes updates back to source");
}

void test_commands_shortcuts_and_workspaces() {
    CommandRegistry reg;
    int ran = 0; bool enabled = false; bool checked = false;
    reg.register_command("edit.copy", "Copy", [&]() { ++ran; }, "Edit",
                         [&]() { return enabled; });
    reg.register_command("view.rulers", "Rulers", [&]() { checked = !checked; }, "View",
                         nullptr, [&]() { return checked; });
    std::string invoked;
    reg.command_invoked.connect([&](const CommandInvokedEventArgs& e) { invoked = e.command->id(); });
    CHECK(!reg.execute("edit.copy") && ran == 0, "disabled command does not run");
    enabled = true;
    CHECK(reg.execute("EDIT.COPY") && ran == 1 && invoked == "edit.copy", "case-insensitive execute + event");
    CHECK(reg.get("view.rulers")->is_checkable() && !reg.get("view.rulers")->is_checked(), "checkable initial false");
    reg.execute("view.rulers");
    CHECK(reg.get("view.rulers")->is_checked(), "checkable toggles true");

    std::vector<std::string> log;
    for (auto id : {"tool.rectangle", "tool.text.bold", "edit.bold", "view.toggleAll", "tool.polygon", "file.save"}) {
        reg.register_command(id, id, [&log, id]() { log.push_back(id); });
    }
    ShortcutDispatcher d(reg);
    d.main().bind("F6", "tool.rectangle");
    d.main().bind("Ctrl+B", "edit.bold");
    d.main().bind("Ctrl+K, Ctrl+A", "view.toggleAll");
    d.main().bind("Y", "tool.polygon");
    d.main().bind("Ctrl+S", "file.save");
    d.table("Text editing").bind("Ctrl+B", "tool.text.bold");

    auto G = [](std::string_view s) { KeyGesture g; KeyGesture::try_parse(s, g); return g; };
    CHECK(d.process_key(G("F6")) && log.back() == "tool.rectangle", "single gesture runs command");
    CHECK(d.process_key(G("Ctrl+B")) && log.back() == "edit.bold", "Main table active");
    d.push_context("Text editing");
    CHECK(d.process_key(G("Ctrl+B")) && log.back() == "tool.text.bold", "context overrides Main");
    CHECK(d.process_key(G("F6")) && log.back() == "tool.rectangle", "falls back to Main");
    d.pop_context("Text editing");

    std::size_t before = log.size();
    CHECK(d.process_key(G("Ctrl+K"), false, 1000) && log.size() == before && d.pending_chord().has_value(), "chord prefix waits");
    CHECK(d.process_key(G("Ctrl+A"), false, 1500) && log.back() == "view.toggleAll" && !d.pending_chord().has_value(), "chord completes");
    d.process_key(G("Ctrl+K"), false, 2000);
    CHECK(d.process_key(G("Ctrl+S"), false, 9000) && log.back() == "file.save", "chord timeout recovers");

    CHECK(!d.process_key(G("Y"), true), "plain letter suppressed during text input");
    CHECK(d.process_key(G("Ctrl+S"), true) && log.back() == "file.save", "Ctrl shortcut works during text input");
    CHECK(d.process_key(G("Y"), false) && log.back() == "tool.polygon", "plain letter works outside text input");
    CHECK(d.gesture_text("view.toggleAll") == std::optional<std::string>("Ctrl+K, Ctrl+A"), "gesture text for menus");

    // Conflicts
    ShortcutTable tbl("Main");
    tbl.bind("Ctrl+K", "a");
    tbl.bind("Ctrl+M, Ctrl+M", "b");
    KeyChord ck, ckc, cm, cj;
    KeyChord::try_parse("Ctrl+K", ck);
    KeyChord::try_parse("Ctrl+K, Ctrl+C", ckc);
    KeyChord::try_parse("Ctrl+M", cm);
    KeyChord::try_parse("Ctrl+J", cj);
    CHECK(tbl.conflicts(ck).size() == 1 && tbl.conflicts(ck)[0].command_id == "a", "exact conflict");
    CHECK(tbl.conflicts(ckc).size() == 1 && tbl.conflicts(ckc)[0].command_id == "a", "chord prefix conflict");
    CHECK(tbl.conflicts(cm).size() == 1 && tbl.conflicts(cm)[0].command_id == "b", "single key starting chord conflicts");
    CHECK(tbl.conflicts(cj).empty(), "free key has no conflict");

    // Workspaces
    namespace fs = std::filesystem;
    fs::path tmp = fs::temp_directory_path() / "iui_cpp_ws_test";
    fs::remove_all(tmp);
    WorkspaceManager wm(d, tmp.string());
    wm.default_toolbars.push_back({"standard", "Standard", true, {"tool.rectangle", "-", "tool.polygon"}});
    wm.capture_defaults();
    Workspace mine; mine.name = "Mine";
    wm.apply(mine);
    CHECK(wm.current().toolbars.size() == 1 && wm.current().toolbars[0].items.size() == 3, "default toolbars cloned");
    KeyChord kr, kf6;
    KeyChord::try_parse("R", kr); KeyChord::try_parse("F6", kf6);
    wm.assign_shortcut("Main", kr, "tool.rectangle");
    wm.remove_shortcut("Main", kf6);
    CHECK(d.main().lookup(kr) == std::optional<std::string>("tool.rectangle"), "workspace assign applies");
    CHECK(!d.main().lookup(kf6).has_value(), "workspace remove applies");
    wm.current().dock_layout = "{\"left\":[]}";
    wm.save();
    auto avail = wm.available();
    CHECK(std::find(avail.begin(), avail.end(), "Mine") != avail.end(), "saved workspace listed");
    wm.reset_to_defaults();
    CHECK(!d.main().lookup(kr).has_value() && d.main().lookup(kf6) == std::optional<std::string>("tool.rectangle"), "reset restores defaults");
    Workspace loaded = wm.load("Mine");
    wm.apply(loaded);
    CHECK(d.main().lookup(kr) == std::optional<std::string>("tool.rectangle"), "loaded workspace re-applies override");
    CHECK(loaded.dock_layout == std::optional<std::string>("{\"left\":[]}"), "dock layout round-trips");
    fs::remove_all(tmp);
}

void test_drawing_icons_and_renderers() {
    PathData p;
    p.move_to(0, 0).line_to(10, 0).cubic_to(1, 2, 3, 4, 5.25f, 6).close();
    auto segs = PathData::parse(p.str());
    CHECK(segs.size() == 4 && segs[2].op == 'C' && std::abs(segs[2].args[4] - 5.25f) < 1e-4f, "PathData round-trip");
    PathData e; e.ellipse(10, 10, 5, 5);
    auto es = PathData::parse(e.str());
    int cubics = 0; for (auto& s : es) if (s.op == 'C') ++cubics;
    CHECK_EQ(cubics, 4, "ellipse has 4 cubic segments");

    DisplayList dl;
    DrawingContext dc(dl, Matrix::translation(100, 50));
    dc.line({10, 0}, {0, 10}, 0xFF000000u);
    CHECK(dl.commands()[0].kind == DrawKind::Line && std::abs(dl.commands()[0].rect.x - 110.f) < 1e-4f, "line translates");
    dc.fill_path(p.str(), 0xFFFF0000u, Matrix::scaling(2, 2));
    CHECK(dl.commands()[1].kind == DrawKind::FillPath && std::abs(dl.commands()[1].transform.m11 - 2.f) < 1e-4f &&
          std::abs(dl.commands()[1].transform.dx - 100.f) < 1e-4f, "fill_path carries composed transform");
    dc.stroke_path(p.str(), 0xFF000000u, Matrix::scaling(4, 4), 1.f, false, true);
    CHECK(dl.commands()[2].kind == DrawKind::StrokePath, "stroke_path emitted");
    CHECK_NEAR(dl.commands()[2].thickness, 0.25f, 1e-4, "screen-width stroke divides by zoom");
    std::size_t before = dl.commands().size();
    dc.fill_rect({0, 0, 5, 5}, 0x00FFFFFFu);
    CHECK_EQ(dl.commands().size(), before, "transparent fill skipped");
    dc.push_clip({0, 0, 1, 1});
    dc.finish();
    CHECK(dl.commands().back().kind == DrawKind::PopClip, "finish closes open clips");

    // Icons + IconRasterizer (all 217 icons!)
    CHECK(Icons::names().size() >= 200, "full 217-icon catalog loaded");
    CHECK(Icons::has("rectangle") && Icons::has("save") && !Icons::has("no-such-icon"), "icon lookup");
    IconDefinition sq{"", "M 4 4 L 20 4 L 20 20 L 4 20 Z"};
    std::vector<std::uint32_t> px(24 * 24, 0);
    IconRasterizer::draw(px, 24, 24, sq, 0, 0, 24, 0xFF000000u);
    CHECK((px[12 * 24 + 12] >> 24) == 0xFF && (px[1 * 24 + 1] >> 24) == 0, "rasterized square covers center not corner");
    IconRasterizer::halo(px, 24, 24, 1);
    CHECK(px[3 * 24 + 12] == 0xFFFFFFFFu && px[1 * 24 + 12] == 0, "halo adds 1px white rim");
    auto named = IconRasterizer::render("rectangle", 32);
    int lit = 0; for (auto c : named) if ((c >> 24) > 0) ++lit;
    CHECK(named.size() == 32 * 32 && lit > 50, "named icon renders pixels");
    CHECK(IconRasterizer::render("no-such-icon", 32).empty(), "unknown icon returns empty");
}

void test_styling_and_docking() {
    ResourceDictionary rd;
    rd.set("Accent", Color{0xFF0067C0u});
    CHECK_EQ(rd.find_or<Color>("Accent", 0u), 0xFF0067C0u, "ResourceDictionary get/set");

    // Docking model + JSON round-trip + DockHost
    TextVisual obj_v("obj"), prop_v("prop");
    DockManager dm;
    dm.register_docker(std::make_unique<Docker>("objects", "Objects", &obj_v));
    dm.register_docker(std::make_unique<Docker>("props", "Properties", &prop_v));
    dm.dock("objects", DockSide::Right);
    dm.dock("props", DockSide::Right);
    CHECK(dm.get("objects")->is_open() && dm.get("props")->is_open(), "dockers opened");
    dm.activate("props");
    std::string json = dm.save_layout();
    DockManager dm2;
    dm2.register_docker(std::make_unique<Docker>("objects", "Objects", &obj_v));
    dm2.register_docker(std::make_unique<Docker>("props", "Properties", &prop_v));
    dm2.load_layout(json);
    CHECK(dm2.get("objects")->is_open() && dm2.get("props")->is_open(), "dock layout JSON round-trip restores open dockers");

    DockHost host(dm);
    Border center;
    host.set_center(&center);
    host.measure({800.f, 600.f});
    host.arrange({0.f, 0.f, 800.f, 600.f});
    DisplayList dl;
    DisplayListBuilder().render(host, dl);
    CHECK(!dl.commands().empty(), "DockHost renders display list");
}

} // namespace

int main() {
    test_base_and_json();
    test_properties_and_visual_tree();
    test_text_layout();
    test_layout_panels();
    test_animation_and_composition();
    test_binding();
    test_commands_shortcuts_and_workspaces();
    test_drawing_icons_and_renderers();
    test_styling_and_docking();
    return finish("core_modules_tests");
}
