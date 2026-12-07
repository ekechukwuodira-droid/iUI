// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/controls/menus/menus.hpp"
#include <algorithm>
#include <cmath>
#include "iui/core/layout/text_layout/text_layout.hpp"
#include "iui/core/rendering/icons/icons.hpp"

namespace iui {

MenuItem::MenuItem(std::string hdr) {
    header = std::move(hdr);
    set_focusable(true);
    key_down.connect([this](KeyEventArgs& e) {
        if ((e.key == Keys::Enter || e.key == Keys::Space) && is_enabled_item) { invoke(); e.handled = true; }
    });
    pointer_released.connect([this](PointerEventArgs& e) {
        if (e.is_primary() && is_enabled_item) { invoke(); e.handled = true; }
    });
}

void MenuItem::invoke() {
    if (!is_enabled_item) return;
    if (command && command->can_execute(command_parameter)) command->execute(command_parameter);
    invoked.emit();
}

Size MenuItem::measure_core(Size) {
    float w = TextLayoutEngine::measure_width(header, {"Segoe UI", 13.f}) + 24.f;
    return {std::max(60.f, w), 26.f};
}

void MenuItem::render(DrawingContext& dc) {
    dc.text_in_box(bounds(), header, is_enabled_item ? 0xFF202124u : 0xFFA0A4A8u, 13.f, 8.f);
}

void Menu::open() {
    if (open_) return;
    open_ = true;
    opened.emit();
    invalidate_render();
}

void Menu::close() {
    if (!open_) return;
    open_ = false;
    closed.emit();
    invalidate_render();
}

void Menu::render(DrawingContext& dc) {
    if (!open_) return;
    dc.box(bounds(), 0xFFFFFFFFu, 0xFFB8C0C8u, 3.f);
}

Size ToolBar::measure_core(Size available) {
    float w = 0.f, h = 0.f;
    for (auto& c : children()) {
        c->measure(available);
        w += c->desired_size().width;
        h = std::max(h, c->desired_size().height);
    }
    return {w, h};
}

void ToolBar::arrange_core(const Rect& r) {
    float x = r.x;
    for (auto& c : children()) {
        float w = c->desired_size().width;
        c->arrange({x, r.y, w, r.height});
        x += w;
    }
}

void MenuBar::open(Menu* menu) {
    if (open_menu_) open_menu_->close();
    open_menu_ = menu;
    if (open_menu_) open_menu_->open();
}

void MenuBar::close() {
    if (open_menu_) open_menu_->close();
    open_menu_ = nullptr;
}

SplitButton::SplitButton(std::string text)
    : Button(std::move(text)), secondary_(std::make_unique<Button>("...")) {
    secondary_->clicked.connect([this] { secondary_clicked.emit(); });
}

void SplitButton::render(DrawingContext& dc) {
    dc.box(bounds(), 0xFFF5F7FAu, 0xFF9AA6B2u, UiMetrics::kCornerRadius);
    if (!text().empty()) dc.text_in_box(bounds(), text(), 0xFF202124u, 13.f, 6.f, false, 700.f);
}

// ----------------------------------------------------------------------------- MenuEntry

std::vector<MenuEntry> MenuEntry::from_ids(const std::vector<std::string>& ids) {
    std::vector<MenuEntry> out;
    out.reserve(ids.size());
    for (const auto& id : ids) out.push_back(id == "-" ? separator() : command(id));
    return out;
}

std::vector<MenuEntry> MenuEntry::shown(const std::vector<MenuEntry>& entries) {
    std::vector<MenuEntry> list;
    for (const auto& e : entries) {
        if (e.visible && !e.visible()) continue;
        if (e.is_separator && (list.empty() || list.back().is_separator)) continue;
        list.push_back(e);
    }
    while (!list.empty() && list.back().is_separator) list.pop_back();
    return list;
}

// ----------------------------------------------------------------------------- CommandMenuPanel

CommandMenuPanel::CommandMenuPanel(CommandMenuBar& bar, const std::vector<MenuEntry>& items, CommandMenuPanel* parent)
    : bar_(&bar), items_(MenuEntry::shown(items)), parent_panel_(parent) {
    pointer_moved.connect([this](PointerEventArgs& e) {
        int i = row_at(e.position);
        if (i != hover_) {
            hover_ = i;
            invalidate_render();
            if (i >= 0 && items_[static_cast<std::size_t>(i)].is_submenu()) open_submenu(i);
            else close_submenu();
        }
    });
    pointer_released.connect([this](PointerEventArgs& e) {
        if (e.button == PointerButton::Left) activate(row_at(e.position));
    });
}

std::string CommandMenuPanel::label_of(const MenuEntry& e) const {
    if (!e.header.empty()) return e.header;
    if (!e.command_id.empty()) {
        if (auto* c = bar_->registry().get(e.command_id)) return c->label;
        return e.command_id;
    }
    return {};
}

std::string CommandMenuPanel::gesture_of(const MenuEntry& e) const {
    if (!e.command_id.empty() && bar_->shortcuts()) {
        if (auto g = bar_->shortcuts()->gesture_text(e.command_id)) return *g;
    }
    return {};
}

bool CommandMenuPanel::enabled_of(const MenuEntry& e) const {
    if (e.is_submenu()) return true;
    if (e.command_id.empty()) return false;
    auto* c = bar_->registry().get(e.command_id);
    return c && c->can_execute({{}, "menu"});
}

bool CommandMenuPanel::checked_of(const MenuEntry& e) const {
    if (e.command_id.empty()) return false;
    auto* c = bar_->registry().get(e.command_id);
    return c && c->is_checkable() && c->is_checked();
}

float CommandMenuPanel::preferred_width() const {
    TextLayoutOptions font{"Segoe UI", 13.f};
    float label = 80.f, gesture = 0.f;
    for (const auto& e : items_) {
        if (e.is_separator) continue;
        label = std::max(label, TextLayoutEngine::measure_width(label_of(e), font));
        gesture = std::max(gesture, TextLayoutEngine::measure_width(gesture_of(e), font));
    }
    return 28.f + label + 32.f + gesture + 24.f;
}

float CommandMenuPanel::preferred_height() const {
    float h = 6.f;
    for (const auto& e : items_) h += e.is_separator ? kSeparatorHeight : kRowHeight;
    return h;
}

float CommandMenuPanel::row_top(int index) const {
    float y = bounds().y + 3.f;
    for (int k = 0; k < index && k < static_cast<int>(items_.size()); ++k)
        y += items_[static_cast<std::size_t>(k)].is_separator ? kSeparatorHeight : kRowHeight;
    return y;
}

int CommandMenuPanel::row_at(Point p) const {
    if (!bounds().contains(p)) return -1;
    float y = bounds().y + 3.f;
    for (int i = 0; i < static_cast<int>(items_.size()); ++i) {
        float h = items_[static_cast<std::size_t>(i)].is_separator ? kSeparatorHeight : kRowHeight;
        if (p.y >= y && p.y < y + h) return items_[static_cast<std::size_t>(i)].is_separator ? -1 : i;
        y += h;
    }
    return -1;
}

void CommandMenuPanel::activate(int i) {
    if (i < 0 || i >= static_cast<int>(items_.size())) return;
    const auto& e = items_[static_cast<std::size_t>(i)];
    if (e.is_separator || !enabled_of(e)) return;
    if (e.is_submenu()) { hover_ = i; invalidate_render(); open_submenu(i); return; }
    if (!e.command_id.empty()) {
        std::string id = e.command_id;
        CommandMenuBar* bar = bar_;
        bar->invoke(id);
    }
}

bool CommandMenuPanel::handle_key(Keys key) {
    if (open_submenu_ && open_submenu_->handle_key(key)) return true;
    switch (key) {
        case Keys::Down: move(+1); return true;
        case Keys::Up: move(-1); return true;
        case Keys::Enter: activate(hover_); return true;
        case Keys::Right:
            if (hover_ >= 0 && items_[static_cast<std::size_t>(hover_)].is_submenu()) {
                open_submenu(hover_);
                if (open_submenu_) open_submenu_->move(+1);
                return true;
            }
            return false;
        case Keys::Left:
            if (parent_panel_) { parent_panel_->close_submenu(); return true; }
            return false;
        default: return false;
    }
}

bool CommandMenuPanel::close_deepest_submenu() {
    if (!open_submenu_) return false;
    if (!open_submenu_->close_deepest_submenu()) close_submenu();
    return true;
}

void CommandMenuPanel::move(int d) {
    if (items_.empty()) return;
    int n = static_cast<int>(items_.size());
    int i = hover_;
    for (int step = 0; step < n; ++step) {
        i = (i + d + n) % n;
        if (!items_[static_cast<std::size_t>(i)].is_separator) break;
    }
    hover_ = i;
    invalidate_render();
}

void CommandMenuPanel::open_submenu(int i) {
    close_submenu();
    open_submenu_ = std::make_unique<CommandMenuPanel>(*bar_, items_[static_cast<std::size_t>(i)].children, this);
}

void CommandMenuPanel::close_submenu() {
    open_submenu_.reset();
    if (sub_popup_) { sub_popup_->close(); sub_popup_.reset(); }
}

void CommandMenuPanel::render(DrawingContext& dc) {
    dc.box(bounds(), ProTheme::white, ProTheme::border, 4.f);
    TextLayoutOptions font{"Segoe UI", 13.f};
    for (int i = 0; i < static_cast<int>(items_.size()); ++i) {
        const auto& e = items_[static_cast<std::size_t>(i)];
        float y = row_top(i);
        if (e.is_separator) {
            dc.line({bounds().x + 28.f, y + kSeparatorHeight * 0.5f},
                    {bounds().right() - 6.f, y + kSeparatorHeight * 0.5f}, ProTheme::border);
            continue;
        }
        Rect row{bounds().x + 3.f, y, bounds().width - 6.f, kRowHeight};
        bool en = enabled_of(e);
        if (i == hover_ && en) dc.fill_rect(row, ProTheme::hover, 1.f, ProTheme::kRadius);
        Color col = en ? ProTheme::text : 0xFFA0A4A8u;
        std::string icon = (!e.command_id.empty() && bar_->registry().get(e.command_id))
            ? bar_->registry().get(e.command_id)->icon : std::string{};
        const IconDefinition* idef = Icons::get(icon);
        bool has_icon = idef && idef->is_layered();
        if (checked_of(e)) {
            if (has_icon) {
                Rect box{row.x + 2.f, y + 2.f, 24.f, kRowHeight - 4.f};
                dc.fill_rect(box, ProTheme::accent_light, 1.f, ProTheme::kRadius);
                dc.stroke_rect(box, 0xFF7FB2E5u, 1.f, ProTheme::kRadius);
            } else {
                dc.text_in_box({row.x + 7.f, y, 16.f, kRowHeight}, "\xE2\x9C\x93", col, 12.5f, 0.f);
            }
        }
        if (has_icon) Icons::draw(dc, icon, {row.x + 6.f, std::round(y + (kRowHeight - 16.f) * 0.5f), 16.f, 16.f}, col, 0xFF0067C0u, 1.6f, !en);
        dc.text_in_box({row.x + 28.f, y, std::max(1.f, row.width - 28.f), kRowHeight}, label_of(e), col, 12.5f, 0.f);
        std::string g = gesture_of(e);
        if (!g.empty()) {
            float gw = TextLayoutEngine::measure_width(g, font);
            dc.text_in_box({row.right() - 20.f - gw, y, 200.f, kRowHeight}, g, ProTheme::subtle_text, 11.5f, 0.f);
        }
        if (e.is_submenu()) dc.text_in_box({row.right() - 16.f, y, 12.f, kRowHeight}, ">", col, 13.f, 0.f);
    }
}

// ----------------------------------------------------------------------------- CommandMenuBar

CommandMenuBar::CommandMenuBar(CommandRegistry& registry, ShortcutDispatcher* shortcuts)
    : registry_(&registry), shortcuts_(shortcuts) {
    pointer_pressed.connect([this](PointerEventArgs& e) {
        if (e.button != PointerButton::Left) return;
        int i = header_at(e.position);
        if (i < 0) return;
        e.handled = true;
        if (open_ == i) close(); else open(i);
    });
    pointer_moved.connect([this](PointerEventArgs& e) {
        int i = header_at(e.position);
        if (i != hover_) { hover_ = i; invalidate_render(); }
        if (open_ >= 0 && i >= 0 && i != open_) open(i);
    });
    pointer_exited.connect([this] { hover_ = -1; invalidate_render(); });
}

MenuDefinition& CommandMenuBar::add(MenuDefinition m) {
    menus_.push_back(std::move(m));
    invalidate_measure();
    return menus_.back();
}

float CommandMenuBar::header_width(int i) const {
    return TextLayoutEngine::measure_width(menus_[static_cast<std::size_t>(i)].header, {"Segoe UI", 13.f}) + 18.f;
}

Rect CommandMenuBar::header_rect(int i) const {
    float x = bounds().x + 2.f;
    for (int k = 0; k < i; ++k) x += header_width(k);
    return {x, bounds().y, header_width(i), bounds().height};
}

int CommandMenuBar::header_at(Point p) const {
    if (!bounds().contains(p)) return -1;
    for (int i = 0; i < static_cast<int>(menus_.size()); ++i)
        if (header_rect(i).contains(p)) return i;
    return -1;
}

void CommandMenuBar::open(int index) {
    if (index < 0 || index >= static_cast<int>(menus_.size())) return;
    close_internal(false);
    open_ = index;
    auto panel = std::make_unique<CommandMenuPanel>(*this, menus_[static_cast<std::size_t>(index)].items, nullptr);
    open_panel_ = panel.get();
    Window* w = window();
    if (w && w->handle() != 0) {
        Rect r = header_rect(index);
        float pw = panel->preferred_width(), ph = panel->preferred_height();
        popup_ = w->show_popup(std::move(panel), r, pw, ph);
        popup_->closed.connect([this] { open_ = -1; open_panel_ = nullptr; invalidate_render(); });
    } else {
        headless_panel_ = std::move(panel);
    }
    invalidate_render();
}

void CommandMenuBar::close() { close_internal(true); }

void CommandMenuBar::close_internal(bool repaint) {
    auto p = std::move(popup_);
    headless_panel_.reset();
    open_ = -1;
    open_panel_ = nullptr;
    if (p) p->close();
    if (repaint) invalidate_render();
}

CommandMenuPanel* CommandMenuBar::show_context_menu(Window& w, Point at, const std::vector<MenuEntry>& items) {
    close_internal(false);
    auto panel = std::make_unique<CommandMenuPanel>(*this, items, nullptr);
    open_panel_ = panel.get();
    if (w.handle() != 0) {
        float pw = panel->preferred_width(), ph = panel->preferred_height();
        popup_ = w.show_popup(std::move(panel), {at.x, at.y, 1.f, 1.f}, pw, ph);
        popup_->closed.connect([this] { open_panel_ = nullptr; });
    } else {
        headless_panel_ = std::move(panel);
    }
    return open_panel_;
}

void CommandMenuBar::invoke(const std::string& command_id) {
    std::string id = command_id;
    close();
    registry_->execute(id, {{}, "menu"});
    command_invoked.emit(id);
}

bool CommandMenuBar::handle_key(const KeyEventArgs& e) {
    if (!open_panel_) return false;
    if (e.key == Keys::Escape) {
        if (open_panel_->close_deepest_submenu()) return true;
        close();
        return true;
    }
    if (open_panel_->handle_key(e.key)) return true;
    if (open_ < 0) return e.key == Keys::Left || e.key == Keys::Right || e.key == Keys::Up || e.key == Keys::Down || e.key == Keys::Enter;
    int n = static_cast<int>(menus_.size());
    if (n <= 0) return false;
    if (e.key == Keys::Left) { open((open_ + n - 1) % n); return true; }
    if (e.key == Keys::Right) { open((open_ + 1) % n); return true; }
    return false;
}

void CommandMenuBar::attach(Window& w) {
    w.preview_key_down.connect([this](KeyEventArgs& e) {
        if (!e.handled && handle_key(e)) e.handled = true;
    });
}

Size CommandMenuBar::measure_core(Size available) {
    return {is_nan(width()) ? (is_finite(available.width) ? available.width : 400.f) : width(), bar_height};
}

void CommandMenuBar::render(DrawingContext& dc) {
    dc.fill_rect(bounds(), ProTheme::panel);
    for (int i = 0; i < static_cast<int>(menus_.size()); ++i) {
        Rect r = header_rect(i);
        Rect hr{r.x + 1.f, r.y + 2.f, std::max(0.f, r.width - 2.f), std::max(0.f, r.height - 4.f)};
        if (i == open_) dc.fill_rect(hr, ProTheme::accent_light, 1.f, ProTheme::kRadius);
        else if (i == hover_) dc.fill_rect(hr, ProTheme::hover, 1.f, ProTheme::kRadius);
        dc.text_in_box(r, menus_[static_cast<std::size_t>(i)].header, ProTheme::text, 12.5f, 0.f, true);
    }
}

} // namespace iui
