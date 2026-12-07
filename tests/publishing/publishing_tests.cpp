// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// Comprehensive tests for the Publishing domain (all 7 modules):
// units, rulers, color, canvas, spelling, dialogs, document accessibility.
#include "check.hpp"
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "iui/core/rendering/renderers/renderers.hpp"
#include "iui/core/window/window.hpp"
#include "iui/publishing/accessibility/document_accessibility.hpp"
#include "iui/publishing/canvas/canvas_host.hpp"
#include "iui/publishing/color/color_controls.hpp"
#include "iui/publishing/dialogs/document_file_dialogs.hpp"
#include "iui/publishing/rulers/rulers.hpp"
#include "iui/publishing/spelling/spelling.hpp"
#include "iui/publishing/units/units.hpp"

using namespace iui;
using namespace iui::publishing;

namespace {

PointerEventArgs make_press(float x, float y, PointerButton b = PointerButton::Left) {
    PointerEventArgs e;
    e.position = {x, y};
    e.button = b;
    e.buttons = b == PointerButton::Left ? PointerButtons::Left
              : b == PointerButton::Right ? PointerButtons::Right
              : b == PointerButton::Middle ? PointerButtons::Middle : PointerButtons::None;
    return e;
}

void test_units_and_spinbox() {
    CHECK_NEAR(UnitConverter::convert(1.0, Unit::Inch, Unit::Millimeter), 25.4, 1e-6, "1 in = 25.4 mm");
    CHECK_NEAR(UnitConverter::convert(72.0, Unit::Point, Unit::Inch), 1.0, 1e-6, "72 pt = 1 in");
    CHECK_NEAR(UnitConverter::convert(96.0, Unit::Pixel, Unit::Inch), 1.0, 1e-6, "96 px = 1 in");
    CHECK_NEAR(UnitConverter::convert(1.0, Unit::Pica, Unit::Point), 12.0, 1e-6, "1 pc = 12 pt");

    double mm = 0.0;
    CHECK(UnitConverter::try_parse("10", Unit::Millimeter, mm) && std::abs(mm - 10.0) < 1e-6, "plain number");
    CHECK(UnitConverter::try_parse("1in", Unit::Millimeter, mm) && std::abs(mm - 25.4) < 1e-6, "unit suffix");
    CHECK(UnitConverter::try_parse("10mm + 1 in", Unit::Point, mm) && std::abs(mm - 35.4) < 1e-6, "mixed unit addition");
    CHECK(UnitConverter::try_parse("2*(3+4)", Unit::Centimeter, mm) && std::abs(mm - 140.0) < 1e-6, "parenthesized expression");
    CHECK(UnitConverter::try_parse("2 * 3mm", Unit::Inch, mm) && std::abs(mm - 6.0) < 1e-6, "scalar * length");
    CHECK(UnitConverter::try_parse("1,5 cm", Unit::Millimeter, mm) && std::abs(mm - 15.0) < 1e-6, "comma decimal");
    CHECK(!UnitConverter::try_parse("abc", Unit::Millimeter, mm), "invalid rejected");
    CHECK(!UnitConverter::try_parse("1/0", Unit::Millimeter, mm), "division by zero rejected");

    UnitSpinBox sb;
    sb.set_display_unit(Unit::Millimeter);
    sb.decimals = 2;
    double changed = -999.0;
    sb.value_changed.connect([&](double v) { changed = v; });
    sb.set_value_mm(25.4);
    CHECK(sb.text_box().text() == "25.4 mm" && changed == -999.0, "programmatic set formats without raising");
    sb.set_display_unit(Unit::Inch);
    CHECK(sb.text_box().text() == "1 in", "changing unit reformats");
    sb.step(1.0);
    CHECK_NEAR(sb.value_mm(), 50.8, 1e-4, "step in display units");
    CHECK_NEAR(changed, 50.8, 1e-4, "step raises value_changed");
    sb.text_box().set_text("10mm*2");
    CHECK(sb.commit() && std::abs(sb.value_mm() - 20.0) < 1e-4, "commit parses expression");
    sb.text_box().set_text("nonsense");
    CHECK(!sb.commit() && std::abs(sb.value_mm() - 20.0) < 1e-4, "invalid commit reverts");
    sb.minimum_mm = 0.0;
    sb.set_value_mm(-3.0);
    CHECK_NEAR(sb.value_mm(), 0.0, 1e-6, "minimum clamps");

    // Tab cycling
    Window w("tabs", 600, 300);
    auto row = std::make_unique<StackPanel>(Orientation::Horizontal);
    auto* x = row->add_child(std::make_unique<UnitSpinBox>());
    auto* y = row->add_child(std::make_unique<UnitSpinBox>());
    w.set_content(std::move(row));
    w.update_layout();
    UnitSpinBox::link_tab_cycle({x, y});
    int arrived = 0;
    y->tab_focused.connect([&]() { ++arrived; });
    w.input().focus.set_focus(&x->text_box());
    x->text_box().set_text("12");
    KeyEventArgs tab; tab.key = Keys::Tab;
    w.process_key_down(tab);
    CHECK(w.input().focus.focused() == &y->text_box() && arrived == 1 && std::abs(x->value_mm() - 12.0) < 1e-5,
          "Tab commits X and advances to Y");
}

void test_rulers() {
    CHECK_NEAR(Ruler::nice_step(1.f, 64.f), 100.0, 1e-6, "nice_step 100");
    CHECK_NEAR(Ruler::nice_step(10.f, 64.f), 10.0, 1e-6, "nice_step 10");
    CHECK_NEAR(Ruler::nice_step(3.7795f, 64.f), 20.0, 1e-6, "nice_step 20");
    auto ticks = Ruler::compute_ticks(50.f, 10.f, 400.f);
    bool has_zero = false, has_ten = false, has_med = false, has_neg = false;
    for (const auto& t : ticks) {
        if (t.kind == TickKind::Major && t.value == 0.0 && std::abs(t.position - 50.f) < 1e-3f) has_zero = true;
        if (t.kind == TickKind::Major && std::abs(t.value - 10.0) < 1e-6 && std::abs(t.position - 150.f) < 1e-3f) has_ten = true;
        if (t.kind == TickKind::Medium) has_med = true;
        if (t.value < 0.0 && t.position < 50.f) has_neg = true;
    }
    CHECK(has_zero && has_ten && has_med && has_neg, "ruler ticks accurate");
    auto flipped = Ruler::compute_ticks(300.f, 10.f, 400.f, true);
    bool flip_ok = false;
    for (const auto& t : flipped) if (std::abs(t.value - 10.0) < 1e-6 && std::abs(t.position - 200.f) < 1e-3f) flip_ok = true;
    CHECK(flip_ok, "vertical ruler counts upward");
    CHECK(Ruler::format_tick(20.0) == "20" && Ruler::format_tick(2.5) == "2.5", "format_tick");
    CHECK(Ruler::compute_ticks(0.f, 1e-7f, 1000.f).size() <= 20001u, "absurd zoom bounded");

    Ruler r(Orientation::Horizontal);
    r.measure({300.f, 50.f}); r.arrange({0.f, 0.f, 300.f, 22.f});
    bool started = false;
    r.guide_drag_started.connect([&](PointerEventArgs&) { started = true; });
    auto p = make_press(100.f, 10.f);
    r.pointer_pressed.emit(p);
    PointerEventArgs mv; mv.position = {100.f, 40.f}; mv.buttons = PointerButtons::Left;
    r.pointer_moved.emit(mv);
    CHECK(started, "dragging out of ruler starts guideline");
}

void test_color_controls() {
    auto [h, s, v] = ColorMath::to_hsv(0xFFFF0000u);
    CHECK_NEAR(h, 0.0, 1e-3, "red hue");
    CHECK_NEAR(s, 1.0, 1e-3, "red sat");
    CHECK_NEAR(v, 1.0, 1e-3, "red val");
    CHECK_EQ(ColorMath::from_hsv(h, s, v), 0xFFFF0000u, "HSV round-trip");

    auto [c, m, y, k] = ColorMath::to_cmyk(0xFF00FFFFu);
    CHECK_NEAR(c, 100.0, 1e-3, "cyan C");
    CHECK_EQ(ColorMath::from_cmyk(c, m, y, k), 0xFF00FFFFu, "CMYK round-trip");

    Color parsed = 0;
    CHECK(ColorMath::try_parse_hex("#1A2B3C", parsed) && parsed == 0xFF1A2B3Cu, "hex parse");
    CHECK(ColorMath::to_hex(0xFF1A2B3Cu) == "#1A2B3C", "hex format");

    ColorPalette pal;
    pal.measure({30.f, 200.f}); pal.arrange({0.f, 0.f, 24.f, 200.f});
    CHECK(pal.swatches()[0].is_none() && pal.index_at({10.f, 5.f}) == 0, "first swatch is None");
    bool is_outline = true; std::string chosen;
    pal.color_chosen.connect([&](const PaletteColorEventArgs& e) { is_outline = e.is_outline; chosen = e.swatch.name; });
    auto lp = make_press(10.f, pal.swatch_size + 5.f, PointerButton::Left);
    pal.pointer_pressed.emit(lp);
    CHECK(!is_outline && chosen == "Black", "left click picks fill");
    auto rp = make_press(10.f, pal.swatch_size * 3.f + 5.f, PointerButton::Right);
    pal.pointer_pressed.emit(rp);
    CHECK(is_outline && chosen == "80% Black", "right click picks outline");

    ColorMixer mixer;
    mixer.set_color(0xFF336699u);
    CHECK_EQ(mixer.color(), 0xFF336699u, "ColorMixer color");
}

class TestScene final : public ICanvasScene {
public:
    Rect doc_bounds{0.f, 0.f, 210.f, 297.f};
    std::vector<CanvasPointerEventArgs> events;
    int renders = 0;

    Rect document_bounds() const override { return doc_bounds; }
    void render(const CanvasRenderContext& c) override {
        ++renders;
        c.drawing->fill_rect(c.to_view(doc_bounds), 0xFFFFFFFFu);
        PathData r; r.rectangle({10.f, 10.f, 50.f, 30.f});
        c.drawing->fill_path(r.str(), 0xFFFF0000u, c.doc_to_view);
    }
    void on_pointer(CanvasPointerEventArgs& e) override { events.push_back(e); e.handled = true; }
    bool on_key(KeyEventArgs& e, bool) override { return e.key == Keys::Delete; }
};

void test_canvas_host() {
    TestScene scene;
    CanvasHost host;
    host.set_scene(&scene);
    host.measure({800.f, 600.f}); host.arrange({100.f, 50.f, 800.f, 600.f});

    host.set_view(2.f, 30.f, 40.f);
    Point v = host.to_view({10.f, 20.f});
    CHECK_NEAR(v.x, 150.f, 1e-3, "doc to view x");
    CHECK_NEAR(v.y, 130.f, 1e-3, "doc to view y");
    Point d = host.to_document(v);
    CHECK_NEAR(d.x, 10.f, 1e-3, "view to doc x");
    CHECK_NEAR(d.y, 20.f, 1e-3, "view to doc y");

    Point anchor{400.f, 300.f};
    Point before = host.to_document(anchor);
    host.zoom_at(anchor, 3.f);
    Point after = host.to_document(anchor);
    CHECK_NEAR(host.zoom(), 6.f, 1e-3, "zoom_at scales zoom");
    CHECK_NEAR(before.x, after.x, 1e-3, "zoom_at keeps cursor x fixed");
    CHECK_NEAR(before.y, after.y, 1e-3, "zoom_at keeps cursor y fixed");

    host.zoom_to_page();
    Rect vis = host.visible_document();
    CHECK(vis.x <= 0.f && vis.y <= 0.f && vis.right() >= 210.f && vis.bottom() >= 297.f, "zoom_to_page fits page");
    Point center = host.to_view({105.f, 148.5f});
    CHECK_NEAR(center.x, 500.f, 0.5, "zoom_to_page centers x");
    CHECK_NEAR(center.y, 350.f, 0.5, "zoom_to_page centers y");

    // Ruler sync callback
    Ruler hr(Orientation::Horizontal), vr(Orientation::Vertical);
    host.on_sync_rulers = [&](const CanvasHost& h) {
        hr.set_origin(h.pan().x);
        hr.set_pixels_per_unit(h.zoom() / static_cast<float>(UnitConverter::per_millimeter(hr.unit)));
        vr.set_flip_vertical(false);
        vr.set_origin(h.pan().y);
        vr.set_pixels_per_unit(h.zoom() / static_cast<float>(UnitConverter::per_millimeter(vr.unit)));
    };
    host.set_view(4.f, 10.f, 20.f);
    CHECK_NEAR(hr.origin(), 10.f, 1e-3, "ruler synced x origin");
    CHECK_NEAR(hr.pixels_per_unit(), 4.f, 1e-3, "ruler synced ppu");

    // Pointer forwarding + middle-drag pan
    auto p = make_press(110.f + 20.f, 70.f + 20.f, PointerButton::Left);
    host.pointer_pressed.emit(p);
    CHECK(!scene.events.empty() && scene.events.back().action == CanvasPointerAction::Down, "pointer forwarded to scene");
    std::size_t before_pan = scene.events.size();
    auto mp = make_press(300.f, 300.f, PointerButton::Middle);
    host.pointer_pressed.emit(mp);
    PointerEventArgs mmv; mmv.position = {350.f, 320.f}; mmv.buttons = PointerButtons::Middle;
    host.pointer_moved.emit(mmv);
    auto mr = make_press(350.f, 320.f, PointerButton::Middle);
    host.pointer_released.emit(mr);
    CHECK_NEAR(host.pan().x, 60.f, 1e-3, "middle drag pans x");
    CHECK_NEAR(host.pan().y, 40.f, 1e-3, "middle drag pans y");
    CHECK_EQ(scene.events.size(), before_pan, "middle drag does not leak to scene");

    // DisplayList rendering + balanced clips
    DisplayList dl;
    DisplayListBuilder().render(host, dl);
    int push_c = 0, pop_c = 0; bool has_path = false;
    for (const auto& cmd : dl.commands()) {
        if (cmd.kind == DrawKind::PushClip) ++push_c;
        if (cmd.kind == DrawKind::PopClip) ++pop_c;
        if (cmd.kind == DrawKind::FillPath) has_path = true;
    }
    CHECK(push_c > 0 && push_c == pop_c && has_path && scene.renders == 1, "CanvasHost renders scene with balanced clips");
}

void test_spelling_dialogs_and_doc_accessibility() {
    auto& sc = SpellChecker::instance();
    sc.add_memory_word("hello", "ig");
    sc.add_memory_word("world", "ig");
    CHECK(sc.can_check("ig"), "word-list language can check");
    auto bad = sc.check("hello wrld", "ig");
    CHECK(bad.size() == 1 && bad[0].word == "wrld", "SpellChecker finds misspelling");
    auto sugg = sc.suggest("wrld", "ig");
    CHECK(!sugg.empty() && sugg[0] == "world", "SpellChecker suggests nearest word");
    sc.ignore("wrld", "ig");
    CHECK(sc.check("hello wrld", "ig").empty(), "SpellChecker ignores word");
    CHECK(sc.check("hello Acmeword", "ig").size() == 1, "an unknown name is flagged");
    sc.add_known_words({"Acmeword"});
    CHECK(sc.check("hello Acmeword ACMEWORD Acmeword's", "ig").empty() && sc.is_known_word("acmeword"),
          "known words pass in any casing and with a possessive");

    TextBox tb;
    tb.set_text("hello zzz");
    SpellingBar bar;
    bar.set_language("ig");
    bar.attach(tb);
    CHECK_EQ(bar.problem_count(), 1, "SpellingBar reports misspelling count");

    // DocumentFileDialogs filter
    CHECK(!DocumentFileDialogs::document_filter().empty(), "DocumentFileDialogs filter non-empty");

    // DocumentAccessibility
    Border doc_vis, page_vis;
    DocumentAccessibility::describe_document(doc_vis, "Newsletter.idoc");
    DocumentAccessibility::describe_page(page_vis, 3, false);
    CHECK(AutomationProperties::get_name(doc_vis) == "Newsletter.idoc", "document name");
    CHECK(AutomationProperties::get_automation_id(doc_vis) == "document-surface", "document id");
    CHECK(AutomationProperties::get_name(page_vis) == "Page 3", "page name");
    CHECK(AutomationProperties::get_help_text(page_vis) == "Virtualized document page", "page help text");
    CHECK(AutomationProperties::get_automation_id(page_vis) == "document-page-3", "page id");
}

} // namespace

int main() {
    test_units_and_spinbox();
    test_rulers();
    test_color_controls();
    test_canvas_host();
    test_spelling_dialogs_and_doc_accessibility();
    return finish("publishing_tests");
}
