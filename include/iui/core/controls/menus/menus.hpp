// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <any>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "iui/core/base/event.hpp"
#include "iui/core/commands/core/commands.hpp"
#include "iui/core/controls/basic/basic.hpp"
#include "iui/core/controls/overlays/overlays.hpp"
#include "iui/core/layout/panels/panels.hpp"
#include "iui/core/styling/theme/theme.hpp"
#include "iui/core/window/window.hpp"

namespace iui {

class MenuItem final : public HeaderedContentControl {
public:
    explicit MenuItem(std::string hdr = {});

    std::shared_ptr<ICommand> command;
    std::any command_parameter;
    bool is_checked = false;
    bool is_enabled_item = true;
    Event<> invoked;

    void invoke();
    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;
};

class Menu : public Control {
public:
    bool is_open() const { return open_; }
    OverlayDismissMode dismiss_mode = OverlayDismissMode::Escape;
    Event<> opened;
    Event<> closed;

    void open();
    void close();
    void toggle() { if (open_) close(); else open(); }

    void render(DrawingContext& dc) override;

private:
    bool open_ = false;
};

class ToolBar : public LayoutPanel {
public:
    ToolBar() { orientation = Orientation::Horizontal; }
protected:
    Size measure_core(Size available) override;
    void arrange_core(const Rect& r) override;
};

class ToolBarSeparator final : public Separator {
public:
    ToolBarSeparator() : Separator(Orientation::Vertical) {}
};

class CommandBar final : public ToolBar {
public:
    bool is_open = true;
    bool is_overflow_open() const { return overflow_open_; }
    void toggle_overflow() { overflow_open_ = !overflow_open_; invalidate_render(); }
private:
    bool overflow_open_ = false;
};

class MenuBar final : public ToolBar {
public:
    Menu* open_menu() const { return open_menu_; }
    void open(Menu* menu);
    void close();
private:
    Menu* open_menu_ = nullptr;
};

class SplitButton final : public Button {
public:
    explicit SplitButton(std::string text = {});
    Button& secondary_button() { return *secondary_; }
    Event<> secondary_clicked;
    void render(DrawingContext& dc) override;

private:
    std::unique_ptr<Button> secondary_;
};

// ----------------------------------------------------------------------------- Command menus

struct MenuEntry {
    std::string command_id;
    std::string header;
    std::vector<MenuEntry> children;
    bool is_separator = false;
    std::function<bool()> visible;

    bool is_submenu() const { return !children.empty(); }

    static MenuEntry separator() { MenuEntry e; e.is_separator = true; return e; }
    static MenuEntry command(std::string id, std::string hdr = {}) {
        MenuEntry e; e.command_id = std::move(id); e.header = std::move(hdr); return e;
    }
    static MenuEntry submenu(std::string hdr, std::vector<MenuEntry> items) {
        MenuEntry e; e.header = std::move(hdr); e.children = std::move(items); return e;
    }
    static std::vector<MenuEntry> from_ids(const std::vector<std::string>& ids);
    static std::vector<MenuEntry> shown(const std::vector<MenuEntry>& entries);
};

struct MenuDefinition {
    std::string header;
    std::vector<MenuEntry> items;
    MenuDefinition(std::string h, std::vector<MenuEntry> its = {}) : header(std::move(h)), items(std::move(its)) {}
};

class CommandMenuBar;

/// One drop-down or submenu list driven by a CommandMenuBar.
class CommandMenuPanel final : public Control {
public:
    static constexpr float kRowHeight = 26.f;
    static constexpr float kSeparatorHeight = 9.f;

    CommandMenuPanel(CommandMenuBar& bar, const std::vector<MenuEntry>& items, CommandMenuPanel* parent = nullptr);

    const std::vector<MenuEntry>& items() const { return items_; }
    CommandMenuPanel* open_submenu_panel() const { return open_submenu_.get(); }
    int hover_index() const { return hover_; }

    float preferred_width() const;
    float preferred_height() const;
    int row_at(Point p) const;
    void activate(int index);
    bool handle_key(Keys key);
    bool close_deepest_submenu();
    void close_submenu();

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override { return {preferred_width(), preferred_height()}; }

private:
    std::string label_of(const MenuEntry& e) const;
    std::string gesture_of(const MenuEntry& e) const;
    bool enabled_of(const MenuEntry& e) const;
    bool checked_of(const MenuEntry& e) const;
    float row_top(int index) const;
    void move(int delta);
    void open_submenu(int index);

    CommandMenuBar* bar_ = nullptr;
    std::vector<MenuEntry> items_;
    CommandMenuPanel* parent_panel_ = nullptr;
    int hover_ = -1;
    std::unique_ptr<CommandMenuPanel> open_submenu_;
    std::unique_ptr<Window> sub_popup_;
};

/// Classic application menu bar (File, Edit, View, ...) backed by CommandRegistry and ShortcutDispatcher.
class CommandMenuBar final : public Control {
public:
    CommandMenuBar(CommandRegistry& registry, ShortcutDispatcher* shortcuts = nullptr);

    CommandRegistry& registry() { return *registry_; }
    ShortcutDispatcher* shortcuts() { return shortcuts_; }
    const std::vector<MenuDefinition>& menus() const { return menus_; }
    float bar_height = 26.f;
    int open_index() const { return open_; }
    CommandMenuPanel* open_panel() const { return open_panel_; }

    Event<const std::string&> command_invoked;

    MenuDefinition& add(MenuDefinition m);
    Rect header_rect(int index) const;
    int header_at(Point p) const;
    void open(int index);
    void close();
    CommandMenuPanel* show_context_menu(Window& window, Point at, const std::vector<MenuEntry>& items);
    void invoke(const std::string& command_id);
    bool handle_key(const KeyEventArgs& e);
    void attach(Window& window);

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    float header_width(int index) const;
    void close_internal(bool repaint);

    CommandRegistry* registry_ = nullptr;
    ShortcutDispatcher* shortcuts_ = nullptr;
    std::vector<MenuDefinition> menus_;
    int hover_ = -1;
    int open_ = -1;
    std::unique_ptr<CommandMenuPanel> headless_panel_;
    std::unique_ptr<Window> popup_;
    CommandMenuPanel* open_panel_ = nullptr;
};

} // namespace iui
