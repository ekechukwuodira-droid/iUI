// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// Comprehensive tests for Waves 5-9 controls & accessibility peers:
// basic, range, scrolling, overlays, text, menus, selection, navigation, pickers, pro, dialogs, peers.
#include "check.hpp"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "iui/core/accessibility/peers/peers.hpp"
#include "iui/core/commands/core/commands.hpp"
#include "iui/core/commands/workspace/workspace.hpp"
#include "iui/core/controls/basic/basic.hpp"
#include "iui/core/controls/dialogs/dialogs.hpp"
#include "iui/core/controls/menus/menus.hpp"
#include "iui/core/controls/navigation/navigation.hpp"
#include "iui/core/controls/overlays/overlays.hpp"
#include "iui/core/controls/pickers/pickers.hpp"
#include "iui/core/controls/pro/pro.hpp"
#include "iui/core/controls/range/range.hpp"
#include "iui/core/controls/scrolling/scroll_viewer.hpp"
#include "iui/core/controls/selection/selection.hpp"
#include "iui/core/controls/text/text_box.hpp"
#include "iui/core/rendering/renderers/renderers.hpp"
#include "iui/core/services/clipboard.hpp"
#include "iui/core/window/window.hpp"
#include "iui/core/animation/timeline/timeline.hpp"

using namespace iui;

namespace {

PointerEventArgs make_press(float x, float y, PointerButton b = PointerButton::Left, bool ctrl = false, int clicks = 1) {
    PointerEventArgs e;
    e.position = {x, y};
    e.button = b;
    e.buttons = b == PointerButton::Left ? PointerButtons::Left
              : b == PointerButton::Right ? PointerButtons::Right : PointerButtons::None;
    e.ctrl = ctrl;
    e.click_count = clicks;
    return e;
}

template <class T, class Pred>
T* find_visual(Visual& root, Pred pred) {
    if (auto* t = dynamic_cast<T*>(&root); t && pred(*t)) return t;
    for (const auto& c : root.children()) {
        if (auto* f = find_visual<T>(*c, pred)) return f;
    }
    return nullptr;
}

void test_basic_range_scroll_overlays() {
    Button btn("Click");
    int clicks = 0;
    btn.clicked.connect([&]() { ++clicks; });
    btn.perform_click();
    CHECK_EQ(clicks, 1, "Button perform_click");

    CheckBox cb("Opt");
    cb.is_three_state = true;
    cb.toggle();
    CHECK(cb.is_checked(), "CheckBox toggle to true");

    RadioButton r1("A", "grp"), r2("B", "grp");
    r1.set_checked(true);
    CHECK(r1.is_checked() && !r2.is_checked(), "RadioButton 1 checked");
    r2.set_checked(true);
    CHECK(!r1.is_checked() && r2.is_checked(), "RadioButton mutual exclusion");

    Expander exp("Details");
    exp.set_expanded(false);
    CHECK(!exp.is_expanded(), "Expander collapse");
    exp.toggle();
    CHECK(exp.is_expanded(), "Expander toggle");

    ToggleSwitch sw("Dark mode");
    sw.toggle();
    CHECK(sw.is_checked(), "ToggleSwitch toggles");

    RatingControl rc;
    rc.set_value(4);
    CHECK_EQ(rc.value(), 4, "RatingControl value");
    rc.set_value(99);
    CHECK_EQ(rc.value(), 5, "RatingControl clamps to max_rating");

    Slider sl;
    sl.set_minimum(0); sl.set_maximum(100); sl.set_value(50);
    sl.increase_large();
    CHECK_NEAR(sl.value(), 60.0, 1e-6, "Slider increase_large");

    ScrollViewer sv;
    sv.horizontal_scroll_bar_visibility = true;
    auto big = std::make_unique<Border>(); big->set_width(500.f); big->set_height(800.f);
    sv.set_content(std::move(big));
    sv.measure({200.f, 200.f}); sv.arrange({0.f, 0.f, 200.f, 200.f});
    sv.scroll_to(50.f, 120.f);
    CHECK_NEAR(sv.offset().x, 50.f, 1e-3, "ScrollViewer horizontal offset");
    CHECK_NEAR(sv.offset().y, 120.f, 1e-3, "ScrollViewer vertical offset");

    // Ownerless Popup must not infinite-recurse or crash!
    Popup orphan;
    orphan.show();
    CHECK(orphan.is_open(), "ownerless popup opens safely");
    orphan.on_escape();
    CHECK(!orphan.is_open(), "popup closes on Escape");

    // ToolTipPresenter
    StackPanel root;
    auto* icon_btn = root.add_child(std::make_unique<IconButton>());
    icon_btn->set_icon("save");
    ToolTipService::set_tooltip(*icon_btn, "Save (Ctrl+S)");
    auto* layer = root.add_child(std::make_unique<OverlayLayer>());
    root.measure({300.f, 200.f}); root.arrange({0.f, 0.f, 300.f, 200.f});
    CHECK(ToolTipPresenter::resolve(icon_btn, {5.f, 5.f}) == std::optional<std::string>("Save (Ctrl+S)"),
          "ToolTipPresenter resolves attached tooltip");
    ToolTipPresenter tips([layer]() { return layer; });
    tips.initial_delay_ms = 0; tips.reshow_delay_ms = 0;
    tips.on_pointer_moved(icon_btn, {icon_btn->bounds().x + 4.f, icon_btn->bounds().y + 4.f}, PointerButtons::None);
    CHECK(tips.is_showing() && tips.text() == std::optional<std::string>("Save (Ctrl+S)"), "ToolTipPresenter shows on hover");
    tips.on_pointer_activity_dismiss();
    CHECK(!tips.is_showing(), "click hides tooltip");
}

void test_text_and_selection_and_menus() {
    // TextBox UTF-8 + undo/redo + IME + clipboard
    TextBox tb;
    tb.insert_text("Hello ");
    tb.insert_text("caf\xC3\xA9");
    CHECK(tb.text() == "Hello caf\xC3\xA9", "TextBox UTF-8 insert");
    tb.backspace();
    CHECK(tb.text() == "Hello caf", "UTF-8 backspace removes whole multi-byte codepoint");
    tb.undo();
    CHECK(tb.text() == "Hello caf\xC3\xA9", "TextBox undo restores text");
    tb.redo();
    CHECK(tb.text() == "Hello caf", "TextBox redo re-applies edit");
    tb.select(0, 5);
    tb.copy();
    CHECK(Clipboard::get_text() == "Hello", "TextBox copy uses Clipboard");
    tb.begin_composition();
    tb.update_composition("!");
    CHECK(tb.is_composing() && tb.composition_text() == "!", "IME composition active");
    tb.commit_composition();
    CHECK(!tb.is_composing(), "IME composition commits");

    NumberBox nb;
    nb.minimum = 0; nb.maximum = 50; nb.set_value(100);
    CHECK_NEAR(nb.value(), 50.0, 1e-6, "NumberBox clamps to maximum");

    // ListBox multi-select
    ListBox lb;
    lb.multi_select = true;
    lb.items().add("Alpha"); lb.items().add("Beta"); lb.items().add("Gamma");
    lb.set_selected_index(0);
    lb.toggle_selection(2);
    CHECK(lb.selected_indices.size() == 2, "ListBox multi-select");

    // ComboBox drop-down + type-ahead
    ComboBox cb;
    cb.items().add("Apple"); cb.items().add("Banana"); cb.items().add("Cherry");
    CHECK_EQ(cb.find_prefix("ba"), 1, "ComboBox prefix search");
    cb.set_selected_index(0);
    cb.open();
    CHECK(cb.is_drop_down_open(), "ComboBox opens");
    cb.close();
    CHECK(!cb.is_drop_down_open(), "ComboBox closes");

    // AutoSuggestBox
    AutoSuggestBox asb;
    asb.suggestions = {"Arial", "Calibri", "Cambria"};
    asb.set_text("ca");
    CHECK_EQ(asb.filtered_suggestions().size(), 2u, "AutoSuggestBox filters case-insensitively");

    // CommandMenuBar
    CommandRegistry reg;
    int ran = 0;
    reg.register_command("edit.copy", "Copy", [&]() { ++ran; }, "Edit");
    reg.register_command("edit.paste", "Paste", [&]() {}, "Edit");
    ShortcutDispatcher sd(reg);
    sd.main().bind("Ctrl+C", "edit.copy");
    CommandMenuBar bar(reg, &sd);
    bar.add(MenuDefinition("File", MenuEntry::from_ids({"edit.copy", "-", "edit.paste"})));
    bar.add(MenuDefinition("View", {MenuEntry::submenu("Tools", MenuEntry::from_ids({"edit.copy"}))}));
    bar.measure({800.f, 30.f}); bar.arrange({0.f, 0.f, 800.f, 26.f});
    bar.open(0);
    CHECK(bar.open_index() == 0 && bar.open_panel() != nullptr, "CommandMenuBar opens menu");
    bar.open_panel()->activate(0);
    CHECK(ran == 1 && bar.open_index() == -1, "CommandMenuBar activate runs command and closes");
    // Hidden-item separator cleanup
    MenuEntry hidden = MenuEntry::command("edit.copy");
    hidden.visible = []() { return false; };
    auto shown = MenuEntry::shown({MenuEntry::separator(), hidden, MenuEntry::separator(), MenuEntry::command("edit.paste"), MenuEntry::separator()});
    CHECK(shown.size() == 1 && shown[0].command_id == "edit.paste", "MenuEntry::shown trims leading/trailing/duplicate separators");
}

void test_navigation_and_pickers() {
    NavigationView nav;
    nav.items().add("Home"); nav.items().add("Settings");
    nav.set_selected_index(1);
    CHECK_EQ(nav.selected_index(), 1, "NavigationView selection");
    nav.toggle_pane();
    CHECK(!nav.is_pane_open(), "NavigationView toggles pane");

    BreadcrumbBar bc;
    bc.items_source = {std::string("Root"), std::string("Docs"), std::string("Report")};
    int invoked = -1;
    bc.item_invoked.connect([&](int idx) { invoked = idx; });
    bc.invoke_item(1);
    CHECK_EQ(invoked, 1, "BreadcrumbBar invokes item");

    PipsPager pager;
    pager.set_number_of_pages(3);
    pager.next(); pager.next(); pager.next();
    CHECK_EQ(pager.selected_page_index(), 2, "PipsPager clamps at last page");
    pager.previous();
    CHECK_EQ(pager.selected_page_index(), 1, "PipsPager previous");

    // CalendarDate & Pickers
    CHECK(CalendarDate::is_leap_year(2024) && !CalendarDate::is_leap_year(2025) && CalendarDate::days_in_month(2024, 2) == 29, "leap year math");
    CalendarDate d{2024, 1, 31};
    auto next_m = d.add_months(1);
    CHECK(next_m.year == 2024 && next_m.month == 2 && next_m.day == 29, "add_months clamps day");
    CHECK(next_m.format() == "2024-02-29", "CalendarDate ISO format");

    CalendarDatePicker cdp;
    cdp.set_selected_date(CalendarDate{2025, 6, 15});
    CHECK(cdp.selected_date().has_value() && cdp.selected_date()->day == 15, "CalendarDatePicker selected date");

    TimePicker tp;
    tp.minimum = {9, 0, 0}; tp.maximum = {17, 0, 0};
    tp.set_time({20, 0, 0});
    CHECK(tp.selected_time() == TimeOfDay(17, 0, 0), "TimePicker clamps to maximum");

    ColorPicker cp;
    cp.set_color(0xFFCC3300u);
    CHECK_EQ(cp.color(), 0xFFCC3300u, "ColorPicker sets color");
}

void test_pro_controls() {
    // Toolbox
    Toolbox tb;
    tb.add_group(ToolGroup("pick", {ToolDefinition{"tool.pick", "Pick", "P"}, ToolDefinition{"tool.free", "Free Transform", "F"}}));
    tb.add_group(ToolGroup("shape", {ToolDefinition{"tool.shape", "Shape", "S", "F10"}, ToolDefinition{"tool.smooth", "Smooth", "~"}}));
    tb.add_group(ToolGroup("rect", {ToolDefinition{"tool.rectangle", "Rectangle", "R", "F6"}}));
    tb.measure({40.f, 400.f}); tb.arrange({0.f, 0.f, 36.f, 200.f});
    CHECK(tb.active_tool() && tb.active_tool()->id == "tool.pick", "first tool active");
    std::string old_id;
    tb.tool_changed.connect([&](const ToolChangedEventArgs& e) { if (e.old_tool) old_id = e.old_tool->id; });
    auto p1 = make_press(18.f, 2.f + tb.cell() * 2.f + 10.f);
    tb.pointer_pressed.emit(p1);
    CHECK(tb.active_tool()->id == "tool.rectangle" && old_id == "tool.pick", "click selects tool");
    auto pr = make_press(18.f, 2.f + tb.cell() + 10.f, PointerButton::Right);
    tb.pointer_pressed.emit(pr);
    CHECK(tb.open_flyout_group() && tb.open_flyout_group()->id() == "shape", "right-click opens flyout");
    CHECK(tb.select_tool("tool.smooth") && tb.groups()[1].current().id == "tool.smooth" && !tb.open_flyout_group(),
          "flyout pick becomes face tool and closes flyout");
    CHECK(tb.tooltip_at({tb.button_rect(2).x + 4.f, tb.button_rect(2).y + 4.f}) == std::optional<std::string>("Rectangle (F6)"),
          "toolbox tooltip includes shortcut");

    // ObjectTree
    ObjectTree tree;
    auto page = std::make_shared<TreeNode>("p1", "Page 1");
    auto layer = page->add(std::make_shared<TreeNode>("l1", "Layer 1"));
    layer->add(std::make_shared<TreeNode>("o1", "Rectangle"));
    layer->add(std::make_shared<TreeNode>("o2", "Ellipse"));
    tree.roots.push_back(page);
    tree.measure({250.f, 300.f}); tree.arrange({0.f, 0.f, 250.f, 300.f});
    CHECK(tree.rows().size() == 4 && tree.rows()[2].depth == 2, "ObjectTree flattens with depth");
    auto c1 = make_press(100.f, 22.f * 2.f + 5.f);
    tree.pointer_pressed.emit(c1);
    CHECK(tree.selected().size() == 1 && tree.selected()[0]->id() == "o1", "ObjectTree click selects");
    auto c2 = make_press(100.f, 22.f * 3.f + 5.f, PointerButton::Left, true);
    tree.pointer_pressed.emit(c2);
    CHECK_EQ(tree.selected().size(), 2u, "ObjectTree Ctrl+click multi-selects");
    auto eye = make_press(250.f - 30.f, 22.f * 2.f + 5.f);
    tree.pointer_pressed.emit(eye);
    CHECK(!tree.find("o1")->is_visible, "ObjectTree eye column toggles visibility");
    auto lck = make_press(250.f - 8.f, 22.f + 5.f);
    tree.pointer_pressed.emit(lck);
    CHECK(layer->is_locked, "ObjectTree lock column toggles lock");
    auto exp_click = make_press(16.f + 5.f, 22.f + 5.f);
    tree.pointer_pressed.emit(exp_click);
    CHECK(!layer->is_expanded && tree.rows().size() == 2, "ObjectTree expander collapses children");

    // SegmentedStatusBar
    SegmentedStatusBar sb;
    sb.add(StatusSegment("pos", 140.f)); sb.add(StatusSegment("hint")); sb.add(StatusSegment("fill", 160.f));
    sb.measure({800.f, 30.f}); sb.arrange({0.f, 0.f, 800.f, 24.f});
    auto rects = sb.segment_rects();
    CHECK_NEAR(rects[1].width, 500.f, 0.1, "star segment takes remaining width");
    sb.set_text("pos", "(10, 20)");
    sb.set_swatches("fill", 0xFFFF0000u, 0xFF000000u);
    CHECK(sb["pos"]->text == "(10, 20)" && sb["fill"]->fill_swatch == std::optional<std::uint32_t>(0xFFFF0000u), "status text & swatch");

    // PropertyBar
    PropertyBar pb;
    int builds = 0;
    pb.register_context("rect", [&]() { ++builds; return std::make_unique<TextVisual>("rect"); });
    pb.register_context("default", []() { return std::make_unique<TextVisual>("def"); });
    CHECK(pb.show_context("unknown", "default") && pb.current_context() == std::optional<std::string>("default"), "PropertyBar fallback");
    CHECK(pb.show_context("rect") && builds == 1, "PropertyBar switches context");
    pb.show_context("default");
    pb.show_context("rect");
    CHECK_EQ(builds, 1, "PropertyBar caches built bar");
}

void test_dialogs_and_peers() {
    // OptionsModel + OptionsDialog
    OptionsModel m;
    int applied = 0, reverted = 0, built = 0;
    {
        OptionsPage p; p.id = "workspace"; p.title = "Workspace";
        p.build = [&]() { ++built; return std::make_unique<TextVisual>("ws"); };
        p.apply = [&]() { ++applied; }; p.revert = [&]() { ++reverted; };
        m.add(std::move(p));
    }
    {
        OptionsPage p; p.id = "workspace.edit"; p.title = "Edit"; p.parent_id = "workspace";
        p.build = []() { return std::make_unique<TextVisual>("edit"); };
        p.keywords = {"nudge", "duplicate"};
        m.add(std::move(p));
    }
    {
        OptionsPage p; p.id = "document"; p.title = "Document";
        p.build = []() { return std::make_unique<TextVisual>("doc"); };
        p.apply = [&]() { applied += 10; };
        m.add(std::move(p));
    }
    bool threw = false;
    try {
        OptionsPage bad; bad.id = "bad"; bad.title = "Bad"; bad.parent_id = "nope";
        bad.build = []() { return std::make_unique<Border>(); };
        m.add(std::move(bad));
    } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw, "OptionsModel rejects unknown parent");
    auto hits = m.search("NUDGE");
    CHECK(hits.size() == 2 && hits[0]->id == "workspace", "OptionsModel search matches keywords + keeps ancestor");
    CHECK(m.select("workspace") && m.select("workspace") && built == 1, "OptionsModel builds page lazily once");
    m.apply();
    CHECK_EQ(applied, 1, "OptionsModel applies only opened pages");
    m.cancel();
    CHECK_EQ(reverted, 1, "OptionsModel reverts opened pages");

    DialogResult closed = DialogResult::None;
    auto view = OptionsDialog::build_view(m, [&](DialogResult r) { closed = r; });
    view->measure({820.f, 600.f}); view->arrange({0.f, 0.f, 820.f, 600.f});
    auto* ok = find_visual<Button>(*view, [](const Button& b) { return b.text() == "OK"; });
    CHECK(ok != nullptr, "OptionsDialog has OK button");
    if (ok) ok->perform_click();
    CHECK(closed == DialogResult::Accept && applied == 2, "OK applies and closes");

    // ShortcutEditorModel + KeyCaptureBox
    CommandRegistry reg;
    reg.register_command("tool.rectangle", "Rectangle", []() {}, "Tools");
    reg.register_command("tool.ellipse", "Ellipse", []() {}, "Tools");
    reg.register_command("edit.paste", "Paste", []() {}, "Edit");
    ShortcutDispatcher sd(reg);
    sd.main().bind("F6", "tool.rectangle");
    sd.main().bind("F7", "tool.ellipse");
    sd.main().bind("Ctrl+K, Ctrl+V", "edit.paste");
    WorkspaceManager wm(sd);
    wm.capture_defaults();
    wm.apply(Workspace{"Default"});
    ShortcutEditorModel sem(reg, wm);
    sem.selected = reg.get("tool.rectangle");
    KeyChord f7, ck;
    KeyChord::try_parse("F7", f7); KeyChord::try_parse("Ctrl+K", ck);
    CHECK(!sem.assign(f7, false), "conflicting assign refused without replace");
    CHECK(sem.assign(f7, true), "assign with replace succeeds in working copy");
    CHECK(sd.resolve(f7) == std::optional<std::string>("tool.ellipse"), "live dispatcher untouched before apply");
    sem.apply();
    CHECK(sd.resolve(f7) == std::optional<std::string>("tool.rectangle"), "apply commits to dispatcher");
    sem.reset_all();
    CHECK(sd.resolve(f7) == std::optional<std::string>("tool.ellipse"), "reset_all restores defaults");

    KeyCaptureBox kcb;
    KeyEventArgs kmod; kmod.key = Keys::Control; kmod.ctrl = true;
    kcb.key_down.emit(kmod);
    CHECK(!kcb.chord().has_value(), "modifier-only ignored");
    KeyEventArgs k1; k1.key = Keys::K; k1.ctrl = true;
    kcb.key_down.emit(k1);
    KeyEventArgs comma; comma.key = Keys::OemComma;
    kcb.key_down.emit(comma);
    KeyEventArgs k2; k2.key = Keys::V; k2.ctrl = true;
    kcb.key_down.emit(k2);
    CHECK(kcb.chord().has_value() && kcb.chord()->to_string() == "Ctrl+K, Ctrl+V", "KeyCaptureBox captures two-key chord");
    CHECK(dynamic_cast<IKeyCaptureTarget*>(&kcb) != nullptr, "KeyCaptureBox implements IKeyCaptureTarget");

    // AutomationPeerFactory
    Button ab("Save");
    ToggleSwitch ats("Auto");
    TextBox atb; atb.set_text("hi");
    ProgressBar apb; apb.set_value(42);
    Expander aexp("More");
    auto* bp = dynamic_cast<ButtonAutomationPeer*>(AutomationPeerFactory::get_peer(ab));
    CHECK(bp != nullptr && bp->name() == "Save" && bp->control_type() == AutomationControlType::Button, "ButtonAutomationPeer");
    auto* tsp = dynamic_cast<ToggleSwitchAutomationPeer*>(AutomationPeerFactory::get_peer(ats));
    CHECK(tsp != nullptr && tsp->name() == "Auto", "ToggleSwitchAutomationPeer");
    tsp->toggle();
    CHECK(ats.is_checked(), "ToggleSwitchAutomationPeer::toggle");
    auto* tbp = dynamic_cast<TextBoxAutomationPeer*>(AutomationPeerFactory::get_peer(atb));
    CHECK(tbp != nullptr && std::any_cast<std::string>(tbp->get_property(AutomationProperty::Value)) == "hi", "TextBoxAutomationPeer");
    tbp->set_value("updated");
    CHECK(atb.text() == "updated", "TextBoxAutomationPeer::set_value");
    auto* pbp = dynamic_cast<ProgressBarAutomationPeer*>(AutomationPeerFactory::get_peer(apb));
    CHECK(pbp != nullptr && std::any_cast<double>(pbp->get_property(AutomationProperty::RangeValue)) == 42.0, "ProgressBarAutomationPeer");
    auto* ecp = dynamic_cast<ExpandCollapseAutomationPeer*>(AutomationPeerFactory::get_peer(aexp));
    CHECK(ecp != nullptr && ecp->state() == ExpandCollapseState::Expanded, "ExpandCollapseAutomationPeer");
    ecp->collapse();
    CHECK(!aexp.is_expanded() && ecp->state() == ExpandCollapseState::Collapsed, "ExpandCollapseAutomationPeer::collapse");
    AutomationPeerFactory::clear_all();
}

} // namespace

void test_window_drives_tooltips() {
    // Hovering a control in a Window shows its tooltip after the initial delay, driven by the window's frame tick.
    Window w("tips", 400, 300);
    auto content = std::make_unique<StackPanel>();
    auto* btn = content->add_child(std::make_unique<Button>("Save"));
    ToolTipService::set_tooltip(*btn, "Window tooltip text");
    w.set_content(std::move(content));
    w.set_width(400.f); w.set_height(300.f);
    w.show();   // headless host (no platform registered): visible, so it renders
    w.update_layout();
    auto has_tip = [&] {
        const DisplayList list = w.build_display_list();   // keep the list alive while iterating its commands
        for (const auto& c : list.commands())
            if (c.text == "Window tooltip text" && c.rect.width > 20.f) return true;   // placed and sized
        return false;
    };
    PointerEventArgs e;
    e.position = {btn->bounds().x + 4.f, btn->bounds().y + 4.f};
    w.process_pointer_moved(e);
    CHECK(!has_tip(), "tooltip waits for the initial delay");
    for (int i = 0; i < 60; ++i) w.tick_all(0.016);
    w.update_layout();
    CHECK(has_tip(), "Window shows the hovered control's tooltip after the delay");
    PointerEventArgs press = e;
    press.button = PointerButton::Left;
    w.process_pointer_pressed(press);
    CHECK(!has_tip(), "pressing dismisses the tooltip");
}

int main() {
    const char* stage = "start";
    try {
        stage = "basic_range_scroll_overlays"; test_basic_range_scroll_overlays();
        stage = "text_selection_menus"; test_text_and_selection_and_menus();
        stage = "navigation_pickers"; test_navigation_and_pickers();
        stage = "pro_controls"; test_pro_controls();
        stage = "dialogs_peers"; test_dialogs_and_peers();
        stage = "window_tooltips"; test_window_drives_tooltips();
    } catch (const std::exception& ex) {
        std::printf("UNCAUGHT EXCEPTION in %s: %s\n", stage, ex.what());
        return 2;
    }
    return finish("controls_tests");
}
