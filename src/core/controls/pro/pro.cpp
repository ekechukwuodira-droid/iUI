// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/controls/pro/pro.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <stdexcept>

namespace iui {

namespace {

bool iequals(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) return false;
    }
    return true;
}

} // namespace

// ====================================================================== ToolGroup / Toolbox / ToolFlyoutPanel

ToolGroup::ToolGroup(std::string id, std::vector<ToolDefinition> tools)
    : id_(std::move(id)), tools_(std::move(tools)) {
    if (tools_.empty()) throw std::invalid_argument("A tool group needs at least one tool.");
    current_index_ = 0;
    for (std::size_t i = 0; i < tools_.size(); ++i) {
        if (tools_[i].is_available) { current_index_ = i; break; }
    }
}

void ToolGroup::set_current_index(std::size_t idx) {
    if (idx < tools_.size()) current_index_ = idx;
}

Toolbox::Toolbox() {
    pointer_pressed.connect([this](PointerEventArgs& e) { on_pressed(e); });
    pointer_released.connect([this](PointerEventArgs&) {
        long_press_.stop();
        pressed_ = -1;
        invalidate_render();
    });
    pointer_moved.connect([this](PointerEventArgs& e) {
        int h = -1;
        if (customize_rect().contains(e.position)) h = -3;
        else if (has_overflow() && overflow_rect().contains(e.position)) h = -2;
        else h = group_index_at(e.position);
        if (h != hover_) { hover_ = h; invalidate_render(); }
    });
    pointer_exited.connect([this]() {
        if (hover_ != -1) { hover_ = -1; invalidate_render(); }
    });
}

const ToolDefinition* Toolbox::active_tool() const {
    return active_tool_id_.empty() ? nullptr : find(active_tool_id_);
}

std::vector<int> Toolbox::shown_group_indices() const {
    std::vector<int> out;
    out.reserve(groups_.size());
    for (int i = 0; i < static_cast<int>(groups_.size()); ++i) {
        if (is_group_visible(groups_[static_cast<std::size_t>(i)].id())) out.push_back(i);
    }
    return out;
}

bool Toolbox::is_group_visible(std::string_view group_id) const {
    if (iequals(group_id, "pick")) return true;
    return hidden_groups_.find(group_id) == hidden_groups_.end();
}

void Toolbox::set_group_visible(std::string_view group_id, bool visible) {
    if (iequals(group_id, "pick")) return;
    if (visible) hidden_groups_.erase(std::string(group_id));
    else hidden_groups_.insert(std::string(group_id));
    invalidate_measure();
    invalidate_render();
}

float Toolbox::cell() const {
    auto shown = shown_group_indices();
    int slots = static_cast<int>(shown.size()) + 1; // +1 for '+' customize button
    if (bounds().height <= 0.0f || slots <= 0) return button_size;
    float pitch = (bounds().height - 4.0f) / static_cast<float>(slots);
    return std::clamp(pitch, min_button_size, button_size);
}

int Toolbox::visible_group_count() const {
    float c = cell();
    int total = static_cast<int>(shown_group_indices().size());
    if (bounds().height <= 0.0f || static_cast<float>(total + 1) * c + 4.0f <= bounds().height + 0.5f) return total;
    // Reserve 1 slot for overflow '>>' and 1 slot for customize '+'.
    return std::max(0, static_cast<int>((bounds().height - 4.0f - 2.0f * c) / c));
}

Rect Toolbox::customize_rect() const {
    int vis = visible_group_count();
    int slot = has_overflow() ? (vis + 1) : vis;
    return button_rect(slot);
}

ToolGroup& Toolbox::add_group(ToolGroup group) {
    groups_.push_back(std::move(group));
    if (active_tool_id_.empty()) active_tool_id_ = groups_.back().current().id;
    invalidate_measure();
    return groups_.back();
}

ToolGroup* Toolbox::group_of(std::string_view tool_id) {
    for (auto& g : groups_) {
        for (const auto& t : g.tools()) {
            if (iequals(t.id, tool_id)) return &g;
        }
    }
    return nullptr;
}

const ToolGroup* Toolbox::group_of(std::string_view tool_id) const {
    for (const auto& g : groups_) {
        for (const auto& t : g.tools()) {
            if (iequals(t.id, tool_id)) return &g;
        }
    }
    return nullptr;
}

const ToolDefinition* Toolbox::find(std::string_view tool_id) const {
    for (const auto& g : groups_) {
        for (const auto& t : g.tools()) {
            if (iequals(t.id, tool_id)) return &t;
        }
    }
    return nullptr;
}

bool Toolbox::select_tool(std::string_view tool_id) {
    ToolGroup* g = group_of(tool_id);
    if (!g) return false;
    std::size_t idx = 0;
    for (; idx < g->tools().size(); ++idx) {
        if (iequals(g->tools()[idx].id, tool_id)) break;
    }
    if (idx >= g->tools().size()) return false;
    const ToolDefinition& tool = g->tools()[idx];
    if (!tool.is_available) {
        close_flyout();
        unavailable_tool_chosen.emit(tool);
        invalidate_render();
        return false;
    }
    g->set_current_index(idx);
    close_flyout();
    const ToolDefinition* old = active_tool();
    if (old && iequals(old->id, tool.id)) {
        invalidate_render();
        return true;
    }
    active_tool_id_ = tool.id;
    invalidate_render();
    ToolChangedEventArgs args{old, &tool};
    tool_changed.emit(args);
    return true;
}

int Toolbox::group_index_at(Point p) const {
    if (!bounds().contains(p)) return -1;
    int slot = static_cast<int>((p.y - bounds().y - 2.0f) / cell());
    auto shown = shown_group_indices();
    int vis = visible_group_count();
    if (slot < 0 || slot >= vis || slot >= static_cast<int>(shown.size())) return -1;
    return shown[static_cast<std::size_t>(slot)];
}

Rect Toolbox::button_rect(int slot) const {
    float c = cell();
    return {bounds().x + 2.0f, bounds().y + 2.0f + static_cast<float>(slot) * c, bounds().width - 4.0f, c - 4.0f};
}

std::optional<std::string> Toolbox::tooltip_at(Point p) const {
    if (customize_rect().contains(p)) return std::string("Customize toolbox");
    if (has_overflow() && overflow_rect().contains(p)) return std::string("More tools");
    int i = group_index_at(p);
    if (i < 0) return std::nullopt;
    const auto& g = groups_[static_cast<std::size_t>(i)];
    const auto& t = g.current();
    std::string text = (t.shortcut.has_value() && !t.shortcut->empty()) ? (t.label + " (" + *t.shortcut + ")") : t.label;
    if (!t.is_available) text += " - coming soon";
    if (g.has_flyout()) text += "\nClick corner triangle or hold for more tools";
    return text;
}

void Toolbox::on_pressed(PointerEventArgs& e) {
    if (customize_rect().contains(e.position)) {
        e.handled = true;
        open_customize();
        return;
    }
    if (has_overflow() && overflow_rect().contains(e.position)) {
        e.handled = true;
        open_overflow();
        return;
    }
    int slot = static_cast<int>((e.position.y - bounds().y - 2.0f) / cell());
    int i = group_index_at(e.position);
    if (i < 0) return;
    e.handled = true;
    auto& g = groups_[static_cast<std::size_t>(i)];
    Rect r = button_rect(slot);
    bool on_triangle = g.has_flyout() && e.position.x > r.right() - 10.0f && e.position.y > r.bottom() - 10.0f;
    if (e.button == PointerButton::Right || (e.button == PointerButton::Left && on_triangle)) {
        open_flyout(g.id());
        return;
    }
    if (e.button != PointerButton::Left) return;
    pressed_ = i;
    std::string group_id = g.id();
    std::string cur_id = g.current().id;
    bool cur_avail = g.current().is_available;
    bool has_fly = g.has_flyout();
    select_tool(cur_id);
    if (e.click_count == 2 && cur_avail) {
        long_press_.stop();
        pressed_ = -1;
        if (const auto* t = find(cur_id)) tool_double_clicked.emit(*t);
        return;
    }
    if (has_fly) {
        long_press_.start(long_press_ms, [this, i, group_id]() {
            if (pressed_ == i) open_flyout(group_id);
        });
    }
}

void Toolbox::open_flyout(std::string_view group_id) {
    auto shown = shown_group_indices();
    for (int slot = 0; slot < static_cast<int>(shown.size()); ++slot) {
        int i = shown[static_cast<std::size_t>(slot)];
        if (groups_[static_cast<std::size_t>(i)].id() == group_id) {
            if (!groups_[static_cast<std::size_t>(i)].has_flyout()) return;
            show_flyout(groups_[static_cast<std::size_t>(i)], button_rect(slot));
            return;
        }
    }
}

void Toolbox::open_overflow() {
    auto shown = shown_group_indices();
    int vis = visible_group_count();
    std::vector<ToolDefinition> hidden;
    for (int slot = vis; slot < static_cast<int>(shown.size()); ++slot) {
        for (const auto& t : groups_[static_cast<std::size_t>(shown[static_cast<std::size_t>(slot)])].tools()) hidden.push_back(t);
    }
    if (hidden.empty()) return;
    show_flyout(ToolGroup("overflow", std::move(hidden)), overflow_rect());
}

void Toolbox::open_customize() {
    close_flyout();
    Window* win = find_window();
    if (!win || win->handle() == 0) return;
    auto panel = std::make_unique<ToolCustomizePanel>(*this);
    float pw = panel->preferred_width();
    float ph = panel->preferred_height();
    Rect anchor = customize_rect();
    flyout_window_ = win->show_popup(std::move(panel), {anchor.right() + 2.0f, anchor.y, 1.0f, 1.0f}, pw, ph);
    if (flyout_window_) {
        flyout_window_->options().light_dismiss = true;
        flyout_window_->closed.connect([this]() {
            flyout_window_.reset();
            open_flyout_group_.reset();
        });
    }
}

void Toolbox::show_flyout(ToolGroup group, const Rect& anchor) {
    close_flyout();
    open_flyout_group_ = std::make_unique<ToolGroup>(std::move(group));
    flyout_opened.emit(*open_flyout_group_);
    Window* win = find_window();
    if (!win || win->handle() == 0) return;
    auto panel = std::make_unique<ToolFlyoutPanel>(*this, *open_flyout_group_);
    float pw = panel->preferred_width();
    float ph = panel->preferred_height();
    flyout_window_ = win->show_popup(std::move(panel), {anchor.right() + 2.0f, anchor.y, 1.0f, 1.0f}, pw, ph);
    if (flyout_window_) {
        flyout_window_->options().light_dismiss = true;
        flyout_window_->closed.connect([this]() {
            flyout_window_.reset();
            open_flyout_group_.reset();
        });
    }
}

void Toolbox::close_flyout() {
    auto w = std::move(flyout_window_);
    std::shared_ptr<ToolGroup> group(std::move(open_flyout_group_));
    if (!w) return;
    w->close();
    // A click in the flyout closes it while the popup window is still handling that click (its input manager is on
    // the stack, and the panel still reads the group): destroying them here freed memory the click then used. They
    // go once the click is done.
    Window* owner = find_window();
    if (owner && owner->dispatcher()) {
        std::shared_ptr<Window> keep(std::move(w));
        owner->dispatcher()->post([keep, group] {});
    }
}

Window* Toolbox::find_window() const {
    const Visual* v = this;
    while (v) {
        if (auto* w = dynamic_cast<const Window*>(v)) return const_cast<Window*>(w);
        v = v->parent();
    }
    return nullptr;
}

Size Toolbox::measure_core(Size) {
    float w = std::isnan(width()) ? button_size : width();
    float h = std::isnan(height()) ? (static_cast<float>(shown_group_indices().size() + 1) * button_size + 4.0f) : height();
    return {w, h};
}

void Toolbox::render(DrawingContext& dc) {
    dc.fill_rect(bounds(), ProTheme::panel);
    auto shown = shown_group_indices();
    int visible = visible_group_count();
    float icon = std::min(ProTheme::icon_size, cell() - 10.0f);
    const ToolDefinition* act = active_tool();
    for (int slot = 0; slot < visible && slot < static_cast<int>(shown.size()); ++slot) {
        int i = shown[static_cast<std::size_t>(slot)];
        const auto& g = groups_[static_cast<std::size_t>(i)];
        Rect r = button_rect(slot);
        bool active = false;
        if (act) {
            for (const auto& t : g.tools()) {
                if (iequals(t.id, act->id)) { active = true; break; }
            }
        }
        if (active) {
            dc.fill_rect(r, ProTheme::accent_light, 1.0f, ProTheme::kRadius);
            dc.stroke_rect(r, 0xFF7FB2E5u, 1.0f, ProTheme::kRadius);
        } else if (i == hover_) {
            dc.fill_rect(r, ProTheme::hover, 1.0f, ProTheme::kRadius);
        }
        std::uint32_t col = active ? ProTheme::accent : (g.current().is_available ? ProTheme::text : 0xFFA9AFB6u);
        Rect ir{std::round(r.x + (r.width - icon) * 0.5f), std::round(r.y + (r.height - icon) * 0.5f), icon, icon};
        if (!Icons::draw(dc, g.current().icon_name(), ir, col, ProTheme::accent, 1.5f, !g.current().is_available)) {
            dc.text({r.x, r.y + 5.0f, r.width, r.height - 5.0f}, g.current().glyph, ProTheme::text, 16.0f, 400, "Segoe UI Symbol");
        }
        if (g.has_flyout()) {
            PathData path;
            path.move_to(r.right() - 2.0f, r.bottom() - 7.0f)
                .line_to(r.right() - 2.0f, r.bottom() - 2.0f)
                .line_to(r.right() - 7.0f, r.bottom() - 2.0f)
                .close();
            dc.fill_path(path.str(), ProTheme::subtle_text, Matrix::identity());
        }
    }
    if (visible < static_cast<int>(shown.size())) {
        Rect o = overflow_rect();
        if (hover_ == -2) dc.fill_rect(o, ProTheme::hover, 1.0f, ProTheme::kRadius);
        float cx = o.x + o.width * 0.5f;
        float cy = o.y + o.height * 0.5f;
        PathData chev;
        chev.move_to(cx - 6.0f, cy - 4.0f).line_to(cx - 2.0f, cy).line_to(cx - 6.0f, cy + 4.0f)
            .move_to(cx, cy - 4.0f).line_to(cx + 4.0f, cy).line_to(cx, cy + 4.0f);
        dc.stroke_path(chev.str(), ProTheme::text, Matrix::identity(), 1.5f);
    }
    {
        Rect cr = customize_rect();
        if (hover_ == -3) dc.fill_rect(cr, ProTheme::hover, 1.0f, ProTheme::kRadius);
        float cx = std::round(cr.x + cr.width * 0.5f);
        float cy = std::round(cr.y + cr.height * 0.5f);
        dc.line({cx - 4.5f, cy}, {cx + 4.5f, cy}, ProTheme::subtle_text, 1.5f);
        dc.line({cx, cy - 4.5f}, {cx, cy + 4.5f}, ProTheme::subtle_text, 1.5f);
    }
}

ToolFlyoutPanel::ToolFlyoutPanel(Toolbox& owner, ToolGroup group)
    : owner_(&owner), group_(std::move(group)) {
    pointer_moved.connect([this](PointerEventArgs& e) {
        int i = row_at(e.position);
        if (i != hover_) { hover_ = i; invalidate_render(); }
    });
    pointer_released.connect([this](PointerEventArgs& e) {
        int i = row_at(e.position);
        if (i >= 0 && i < static_cast<int>(group_.tools().size()) && owner_) {
            owner_->select_tool(group_.tools()[static_cast<std::size_t>(i)].id);
        }
    });
}

int ToolFlyoutPanel::row_at(Point p) const {
    if (!bounds().contains(p)) return -1;
    int i = static_cast<int>((p.y - bounds().y - 3.0f) / kRowHeight);
    return (i >= 0 && i < static_cast<int>(group_.tools().size())) ? i : -1;
}

std::optional<std::string> ToolFlyoutPanel::tooltip_at(Point p) const {
    int i = row_at(p);
    if (i < 0) return std::nullopt;
    const auto& t = group_.tools()[static_cast<std::size_t>(i)];
    return (t.shortcut.has_value() && !t.shortcut->empty()) ? (t.label + " (" + *t.shortcut + ")") : t.label;
}

void ToolFlyoutPanel::render(DrawingContext& dc) {
    dc.box(bounds(), ProTheme::white, ProTheme::border, 4.0f);
    const ToolDefinition* act = owner_ ? owner_->active_tool() : nullptr;
    for (std::size_t i = 0; i < group_.tools().size(); ++i) {
        const auto& t = group_.tools()[i];
        Rect row{bounds().x + 3.0f, bounds().y + 3.0f + static_cast<float>(i) * kRowHeight, bounds().width - 6.0f, kRowHeight};
        if (static_cast<int>(i) == hover_) dc.fill_rect(row, ProTheme::hover, 1.0f, ProTheme::kRadius);
        if (act && iequals(t.id, act->id)) {
            dc.fill_rect({row.x, row.y + 5.0f, 3.0f, row.height - 10.0f}, ProTheme::accent, 1.0f, 1.5f);
        }
        std::uint32_t col = t.is_available ? ProTheme::text : 0xFFA9AFB6u;
        float isz = ProTheme::icon_size;
        if (!Icons::draw(dc, t.icon_name(), {row.x + 9.0f, std::round(row.y + (row.height - isz) * 0.5f), isz, isz}, col, ProTheme::accent, 1.5f, !t.is_available)) {
            dc.text({row.x + 8.0f, row.y + 5.0f, 24.0f, row.height - 5.0f}, t.glyph, col, 15.0f, 400, "Segoe UI Symbol");
        }
        dc.text_in_box({row.x + 36.0f, row.y, std::max(0.0f, row.width - 120.0f), row.height}, t.label, col, 12.5f, 0.0f);
        if (!t.is_available) {
            dc.text_in_box({row.right() - 78.0f, row.y, 74.0f, row.height}, "coming soon", 0xFFA9AFB6u, 11.0f, 0.0f);
        } else if (t.shortcut.has_value() && !t.shortcut->empty()) {
            dc.text_in_box({row.right() - 70.0f, row.y, 66.0f, row.height}, *t.shortcut, ProTheme::subtle_text, 11.5f, 0.0f);
        }
    }
}

ToolCustomizePanel::ToolCustomizePanel(Toolbox& owner) : owner_(&owner) {
    pointer_moved.connect([this](PointerEventArgs& e) {
        int i = row_at(e.position);
        if (i != hover_) { hover_ = i; invalidate_render(); }
    });
    pointer_exited.connect([this]() {
        if (hover_ != -1) { hover_ = -1; invalidate_render(); }
    });
    pointer_released.connect([this](PointerEventArgs& e) {
        int i = row_at(e.position);
        if (!owner_ || i < 0 || i >= static_cast<int>(owner_->groups().size())) return;
        const auto& g = owner_->groups()[static_cast<std::size_t>(i)];
        if (iequals(g.id(), "pick")) return;
        owner_->set_group_visible(g.id(), !owner_->is_group_visible(g.id()));
        invalidate_render();
    });
}

float ToolCustomizePanel::preferred_height() const {
    std::size_t n = owner_ ? owner_->groups().size() : 0;
    return static_cast<float>(n) * kRowHeight + 6.0f;
}

int ToolCustomizePanel::row_at(Point p) const {
    if (!bounds().contains(p) || !owner_) return -1;
    int i = static_cast<int>((p.y - bounds().y - 3.0f) / kRowHeight);
    return (i >= 0 && i < static_cast<int>(owner_->groups().size())) ? i : -1;
}

void ToolCustomizePanel::render(DrawingContext& dc) {
    dc.box(bounds(), ProTheme::white, ProTheme::border, 4.0f);
    if (!owner_) return;
    const auto& groups = owner_->groups();
    for (std::size_t i = 0; i < groups.size(); ++i) {
        const auto& g = groups[i];
        Rect row{bounds().x + 3.0f, bounds().y + 3.0f + static_cast<float>(i) * kRowHeight, bounds().width - 6.0f, kRowHeight};
        if (static_cast<int>(i) == hover_) dc.fill_rect(row, ProTheme::hover, 1.0f, ProTheme::kRadius);
        const bool vis = owner_->is_group_visible(g.id());
        const bool locked = iequals(g.id(), "pick");
        Rect box{row.x + 8.0f, std::round(row.y + (row.height - 14.0f) * 0.5f), 14.0f, 14.0f};
        dc.box(box, vis ? ProTheme::accent : ProTheme::white, vis ? ProTheme::accent : ProTheme::border, 2.0f);
        if (vis) {
            PathData chk;
            chk.move_to(box.x + 3.0f, box.y + 7.2f).line_to(box.x + 6.0f, box.y + 10.2f).line_to(box.x + 11.0f, box.y + 4.0f);
            dc.stroke_path(chk.str(), ProTheme::white, Matrix::identity(), 1.6f);
        }
        float isz = 16.0f;
        std::uint32_t col = locked ? ProTheme::subtle_text : ProTheme::text;
        Icons::draw(dc, g.current().icon_name(), {box.right() + 8.0f, std::round(row.y + (row.height - isz) * 0.5f), isz, isz}, col, ProTheme::accent, 1.4f, !g.current().is_available);
        dc.text_in_box({box.right() + 30.0f, row.y, std::max(0.0f, row.right() - box.right() - 34.0f), row.height},
                       g.current().label, col, 12.0f, 0.0f);
    }
}

// ====================================================================== ObjectTree

ObjectTree::ObjectTree() {
    set_focusable(true);
    pointer_pressed.connect([this](PointerEventArgs& e) { on_pressed(e); });
    pointer_wheel.connect([this](PointerEventArgs& e) {
        scroll_by(-e.wheel_delta / 120.0f * row_height * 3.0f);
        e.handled = true;
    });
}

std::vector<TreeRow> ObjectTree::rows() const {
    std::vector<TreeRow> out;
    auto walk = [&](auto&& self, TreeNode* n, int depth) -> void {
        if (!n) return;
        out.push_back({n, depth});
        if (n->is_expanded) {
            for (const auto& c : n->children) self(self, c.get(), depth + 1);
        }
    };
    for (const auto& r : roots) walk(walk, r.get(), 0);
    return out;
}

std::vector<TreeNode*> ObjectTree::all_nodes() const {
    std::vector<TreeNode*> out;
    auto walk = [&](auto&& self, TreeNode* n) -> void {
        if (!n) return;
        out.push_back(n);
        for (const auto& c : n->children) self(self, c.get());
    };
    for (const auto& r : roots) walk(walk, r.get());
    return out;
}

std::vector<TreeNode*> ObjectTree::selected() const {
    std::vector<TreeNode*> out;
    for (TreeNode* n : all_nodes()) {
        if (n->is_selected) out.push_back(n);
    }
    return out;
}

TreeNode* ObjectTree::find(std::string_view id) const {
    for (TreeNode* n : all_nodes()) {
        if (n->id() == id) return n;
    }
    return nullptr;
}

void ObjectTree::scroll_by(float delta) {
    float max_scroll = std::max(0.0f, static_cast<float>(rows().size()) * row_height - bounds().height);
    float s = std::clamp(scroll_ + delta, 0.0f, max_scroll);
    if (s != scroll_) { scroll_ = s; invalidate_render(); }
}

int ObjectTree::row_index_at(Point p) const {
    if (!bounds().contains(p)) return -1;
    int i = static_cast<int>((p.y - bounds().y + scroll_) / std::max(1.0f, row_height));
    auto r = rows();
    return (i >= 0 && i < static_cast<int>(r.size())) ? i : -1;
}

ObjectTree::Part ObjectTree::part_at(Point p, TreeNode*& out_node) const {
    out_node = nullptr;
    int i = row_index_at(p);
    if (i < 0) return Part::None;
    auto r = rows();
    const auto& row = r[static_cast<std::size_t>(i)];
    out_node = row.node;
    float x = p.x - bounds().x;
    if (show_state_columns && x >= bounds().width - 22.0f) return Part::Lock;
    if (show_state_columns && x >= bounds().width - 44.0f) return Part::Visibility;
    float ex = static_cast<float>(row.depth) * indent;
    if (!row.node->children.empty() && x >= ex && x < ex + indent) return Part::Expander;
    return Part::Content;
}

void ObjectTree::select(TreeNode* node, bool add) {
    if (!node) return;
    if (!add) {
        for (TreeNode* n : all_nodes()) n->is_selected = false;
    }
    node->is_selected = add ? !node->is_selected : true;
    invalidate_render();
    selection_changed.emit();
}

void ObjectTree::on_pressed(PointerEventArgs& e) {
    if (e.button != PointerButton::Left) return;
    TreeNode* node = nullptr;
    Part part = part_at(e.position, node);
    if (!node) return;
    e.handled = true;
    switch (part) {
        case Part::Expander:
            node->is_expanded = !node->is_expanded;
            invalidate_render();
            expanded.emit(TreeNodeEventArgs{node});
            break;
        case Part::Visibility:
            node->is_visible = !node->is_visible;
            invalidate_render();
            visibility_toggled.emit(TreeNodeEventArgs{node});
            break;
        case Part::Lock:
            node->is_locked = !node->is_locked;
            invalidate_render();
            lock_toggled.emit(TreeNodeEventArgs{node});
            break;
        case Part::Content:
            select(node, e.ctrl);
            if (e.click_count == 2) node_activated.emit(TreeNodeEventArgs{node});
            break;
        case Part::None:
            break;
    }
}

void ObjectTree::render(DrawingContext& dc) {
    dc.fill_rect(bounds(), ProTheme::white);
    dc.push_clip(bounds());
    auto r = rows();
    int first = std::max(0, static_cast<int>(scroll_ / std::max(1.0f, row_height)));
    for (int i = first; i < static_cast<int>(r.size()); ++i) {
        float y = bounds().y + static_cast<float>(i) * row_height - scroll_;
        if (y > bounds().bottom()) break;
        const auto& row = r[static_cast<std::size_t>(i)];
        TreeNode* n = row.node;
        Rect rect{bounds().x, y, bounds().width, row_height};
        if (n->is_selected) dc.fill_rect(rect, ProTheme::accent_light);
        float x = bounds().x + static_cast<float>(row.depth) * indent;
        if (!n->children.empty()) {
            Icons::draw(dc, n->is_expanded ? "chevron-down" : "chevron-right",
                        {x + 2.0f, y + (row_height - 12.0f) * 0.5f, 12.0f, 12.0f}, ProTheme::subtle_text);
        }
        x += indent;
        if (n->swatch.has_value()) {
            dc.fill_rect({x, y + 6.0f, 10.0f, 10.0f}, *n->swatch);
            dc.stroke_rect({x, y + 6.0f, 10.0f, 10.0f}, ProTheme::border);
            x += 14.0f;
        }
        if (n->glyph.has_value() && !n->glyph->empty()) {
            dc.text({x, y + 3.0f, 18.0f, row_height - 3.0f}, *n->glyph, ProTheme::text, 12.0f, 400, "Segoe UI Symbol");
            x += 18.0f;
        }
        dc.text({x, y + 4.0f, std::max(0.0f, bounds().right() - state_width() - 4.0f - x), row_height - 4.0f},
                n->text, n->is_visible ? ProTheme::text : ProTheme::subtle_text, 12.0f);
        if (!show_state_columns) continue;
        float iy = y + (row_height - 14.0f) * 0.5f;
        Icons::draw(dc, n->is_visible ? "eye" : "eye-off",
                    {bounds().right() - 40.0f, iy, 14.0f, 14.0f}, n->is_visible ? ProTheme::text : ProTheme::subtle_text, 1.2f);
        Icons::draw(dc, n->is_locked ? "lock" : "unlock",
                    {bounds().right() - 19.0f, iy, 14.0f, 14.0f}, n->is_locked ? ProTheme::text : 0xFFB8B8B8u, 1.2f);
    }
    dc.pop_clip();
}

// ====================================================================== SegmentedStatusBar

StatusSegment& SegmentedStatusBar::add(StatusSegment seg) {
    segments_.push_back(std::move(seg));
    invalidate_render();
    return segments_.back();
}

StatusSegment* SegmentedStatusBar::find(std::string_view id) {
    for (auto& s : segments_) if (s.id == id) return &s;
    return nullptr;
}

const StatusSegment* SegmentedStatusBar::find(std::string_view id) const {
    for (const auto& s : segments_) if (s.id == id) return &s;
    return nullptr;
}

void SegmentedStatusBar::set_text(std::string_view id, std::string text) {
    auto* s = find(id);
    if (!s || s->text == text) return;
    s->text = std::move(text);
    invalidate_render();
}

void SegmentedStatusBar::set_swatches(std::string_view id, std::optional<std::uint32_t> fill, std::optional<std::uint32_t> outline) {
    auto* s = find(id);
    if (!s) return;
    s->fill_swatch = fill;
    s->outline_swatch = outline;
    invalidate_render();
}

Size SegmentedStatusBar::measure_core(Size available) {
    return {std::isnan(width()) ? available.width : width(), bar_height};
}

std::vector<Rect> SegmentedStatusBar::segment_rects() const {
    float fixed_w = 0.0f;
    int stars = 0;
    for (const auto& s : segments_) {
        if (std::isnan(s.width)) ++stars;
        else fixed_w += s.width;
    }
    float star = stars == 0 ? 0.0f : std::max(0.0f, bounds().width - fixed_w) / static_cast<float>(stars);
    std::vector<Rect> rects;
    float x = bounds().x;
    for (const auto& s : segments_) {
        float w = std::isnan(s.width) ? star : s.width;
        rects.push_back({x, bounds().y, w, bounds().height});
        x += w;
    }
    return rects;
}

void SegmentedStatusBar::draw_swatch(DrawingContext& dc, const Rect& r, std::uint32_t c, bool outline) {
    if ((c >> 24) == 0) {
        dc.fill_rect(r, ProTheme::white);
        dc.line({r.x, r.bottom()}, {r.right(), r.y}, 0xFFD00000u);
    } else if (outline) {
        dc.fill_rect(r, ProTheme::white);
        dc.stroke_rect({r.x + 1.5f, r.y + 1.5f, r.width - 3.0f, r.height - 3.0f}, c, 3.0f);
    } else {
        dc.fill_rect(r, c);
    }
    dc.stroke_rect(r, ProTheme::subtle_text);
}

void SegmentedStatusBar::render(DrawingContext& dc) {
    dc.fill_rect(bounds(), ProTheme::panel_dark);
    dc.line({bounds().x, bounds().y + 0.5f}, {bounds().right(), bounds().y + 0.5f}, ProTheme::border);
    auto rects = segment_rects();
    for (std::size_t i = 0; i < segments_.size(); ++i) {
        const auto& s = segments_[i];
        const Rect& r = rects[i];
        float x = r.x + 8.0f;
        if (s.fill_swatch.has_value()) { draw_swatch(dc, {x, r.y + 5.0f, 14.0f, 14.0f}, *s.fill_swatch, false); x += 18.0f; }
        if (s.outline_swatch.has_value()) { draw_swatch(dc, {x, r.y + 5.0f, 14.0f, 14.0f}, *s.outline_swatch, true); x += 18.0f; }
        dc.text({x, r.y + 5.0f, std::max(0.0f, r.right() - x - 4.0f), r.height - 5.0f}, s.text, ProTheme::text, 12.0f);
        if (i + 1 < segments_.size()) {
            dc.line({r.right(), r.y + 4.0f}, {r.right(), r.bottom() - 4.0f}, ProTheme::border);
        }
    }
}

// ====================================================================== PropertyBar

bool PropertyBar::CaseInsensitiveLess::operator()(std::string_view a, std::string_view b) const {
    std::size_t n = std::min(a.size(), b.size());
    for (std::size_t i = 0; i < n; ++i) {
        unsigned char ca = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(a[i])));
        unsigned char cb = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(b[i])));
        if (ca != cb) return ca < cb;
    }
    return a.size() < b.size();
}

void PropertyBar::register_context(std::string context, std::function<std::unique_ptr<Visual>()> factory) {
    factories_[context] = std::move(factory);
    cached_.erase(context);
}

bool PropertyBar::has(std::string_view context) const {
    return factories_.find(context) != factories_.end();
}

bool PropertyBar::show_context(std::string_view context, std::string_view fallback) {
    auto it = factories_.find(context);
    if (it == factories_.end()) {
        if (fallback.empty()) return false;
        it = factories_.find(fallback);
        if (it == factories_.end()) return false;
    }
    std::string target = it->first;
    if (current_context_.has_value() && iequals(*current_context_, target)) return true;

    if (current_) {
        auto detached = remove_child(current_);
        if (cache_bars && current_context_.has_value() && detached) {
            cached_[*current_context_] = std::move(detached);
        }
        current_ = nullptr;
    }
    if (!cache_bars) cached_.clear();

    std::unique_ptr<Visual> next_vis;
    auto cit = cached_.find(target);
    if (cit != cached_.end() && cit->second) {
        next_vis = std::move(cit->second);
        cached_.erase(cit);
    } else {
        next_vis = it->second();
    }
    if (next_vis) {
        current_ = add_child(std::move(next_vis));
    }
    current_context_ = target;
    invalidate_measure();
    context_changed.emit(*current_context_);
    return true;
}

void PropertyBar::reset() {
    if (current_) {
        remove_child(current_);
        current_ = nullptr;
    }
    cached_.clear();
    auto prev = current_context_;
    current_context_.reset();
    if (prev.has_value()) show_context(*prev);
}

Size PropertyBar::measure_core(Size available) {
    if (current_) current_->measure({available.width, bar_height});
    return {std::isnan(width()) ? available.width : width(), bar_height};
}

void PropertyBar::arrange_core(const Rect& r) {
    if (current_) {
        current_->arrange({r.x + 4.0f, r.y + 4.0f, std::max(0.0f, r.width - 8.0f), std::max(0.0f, r.height - 8.0f)});
    }
}

// ====================================================================== IconButton

IconButton::IconButton() {
    pointer_entered.connect([this]() { hover_ = true; invalidate_render(); });
    pointer_exited.connect([this]() { hover_ = false; pressed_ = false; invalidate_render(); });
    pointer_pressed.connect([this](PointerEventArgs& e) {
        if (e.button == PointerButton::Left && enabled()) {
            pressed_ = true;
            e.handled = true;
            invalidate_render();
        }
    });
    pointer_released.connect([this](PointerEventArgs& e) {
        bool click = pressed_ && enabled() && bounds().contains(e.position);
        pressed_ = false;
        if (click && is_toggle) checked_ = !checked_;
        invalidate_render();
        if (click) {
            e.handled = true;
            clicked.emit();
        }
    });
}

void IconButton::set_icon(std::optional<std::string> name) {
    if (icon_ == name) return;
    icon_ = std::move(name);
    invalidate_render();
}

void IconButton::set_checked(bool v) {
    if (checked_ == v) return;
    checked_ = v;
    invalidate_render();
}

void IconButton::perform_click() {
    if (!enabled()) return;
    if (is_toggle) {
        checked_ = !checked_;
        invalidate_render();
    }
    clicked.emit();
}

Size IconButton::measure_core(Size) {
    return {std::isnan(width()) ? size : width(), std::isnan(height()) ? size : height()};
}

void IconButton::render(DrawingContext& dc) {
    Rect r{bounds().x + 1.0f, bounds().y + 1.0f, bounds().width - 2.0f, bounds().height - 2.0f};
    if (pressed_ || (is_toggle && checked_)) {
        dc.fill_rect(r, ProTheme::accent_light, 1.0f, ProTheme::kRadius);
        dc.stroke_rect(r, 0xFF7FB2E5u, 1.0f, ProTheme::kRadius);
    } else if (hover_ && enabled()) {
        dc.fill_rect(r, ProTheme::hover, 1.0f, ProTheme::kRadius);
    }
    std::uint32_t col = enabled() ? ProTheme::text : 0xFFA8ACB1u;
    float sz = std::min(ProTheme::icon_size, std::min(r.width, r.height) - 6.0f);
    if (icon_.has_value()) {
        Icons::draw(dc, *icon_, {std::round(r.x + (r.width - sz) * 0.5f), std::round(r.y + (r.height - sz) * 0.5f), sz, sz},
                    col, col, 1.5f, !enabled());
    }
}

// ====================================================================== CommandToolbar

CommandToolbar::CommandToolbar(ToolbarDefinition definition, CommandRegistry& registry, ShortcutDispatcher* shortcuts)
    : definition_(std::move(definition)), registry_(&registry), shortcuts_(shortcuts) {
    auto bg = std::make_unique<Border>();
    bg->set_background(ProTheme::panel);
    auto row = std::make_unique<StackPanel>(Orientation::Horizontal);
    row_ = static_cast<StackPanel*>(bg->set_child(std::move(row)));
    add_child(std::move(bg));
    rebuild();
}

Size CommandToolbar::measure_core(Size available) {
    Size s{};
    for (auto& c : children()) {
        c->measure(available);
        s.width = std::max(s.width, c->desired_size().width);
        s.height = std::max(s.height, c->desired_size().height);
    }
    return s;
}

CommandToolbar::~CommandToolbar() {
    disconnect_all();
}

void CommandToolbar::disconnect_all() {
    for (auto& e : buttons_) {
        if (e.command && e.state_sub_id != 0) e.command->state_changed.disconnect(e.state_sub_id);
    }
    buttons_.clear();
}

void CommandToolbar::rebuild() {
    disconnect_all();
    row_->clear_children();
    for (const auto& item : definition_.items) {
        if (item == "-") {
            auto sep = std::make_unique<Border>();
            sep->set_width(1.0f);
            sep->set_height(22.0f);
            sep->set_background(ProTheme::border);
            sep->set_margin({4.0f, 4.0f, 4.0f, 4.0f});
            row_->add_child(std::move(sep));
            continue;
        }
        UICommand* cmd = registry_->get(item);
        if (!cmd) continue;
        std::string text = cmd->icon.empty() ? cmd->label : cmd->icon;
        std::string tip = cmd->label;
        if (shortcuts_) {
            auto g = shortcuts_->gesture_text(cmd->id());
            if (g.has_value() && !g->empty()) tip += " (" + *g + ")";
        }
        std::string id = cmd->id();
        Visual* btn_ptr = nullptr;
        if (Icons::has(cmd->icon)) {
            auto ib = std::make_unique<IconButton>();
            ib->set_icon(cmd->icon);
            ToolTipService::set_tooltip(*ib, tip);
            ib->is_toggle = cmd->is_checkable();
            ib->clicked.connect([this, id]() {
                registry_->execute(id, CommandContext{nullptr, "toolbar"});
                refresh_state();
            });
            btn_ptr = row_->add_child(std::move(ib));
        } else if (cmd->is_checkable()) {
            auto t = std::make_unique<ToggleButton>(text);
            ToolTipService::set_tooltip(*t, tip);
            t->clicked.connect([this, id]() {
                registry_->execute(id, CommandContext{nullptr, "toolbar"});
                refresh_state();
            });
            btn_ptr = row_->add_child(std::move(t));
        } else {
            auto b = std::make_unique<Button>(text);
            ToolTipService::set_tooltip(*b, tip);
            b->clicked.connect([this, id]() {
                registry_->execute(id, CommandContext{nullptr, "toolbar"});
                refresh_state();
            });
            btn_ptr = row_->add_child(std::move(b));
        }
        int sub = cmd->state_changed.connect([this]() { refresh_state(); });
        buttons_.push_back({cmd, btn_ptr, sub});
    }
    refresh_state();
}

void CommandToolbar::refresh_state() {
    for (auto& e : buttons_) {
        if (!e.command || !e.button) continue;
        e.button->set_enabled(e.command->can_execute(CommandContext{nullptr, "toolbar"}));
        if (auto* t = dynamic_cast<ToggleButton*>(e.button)) t->set_checked(e.command->is_checked());
        if (auto* ib = dynamic_cast<IconButton*>(e.button)) ib->set_checked(e.command->is_checked());
    }
}

} // namespace iui
