// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/docking/view/dock_view.hpp"
#include <algorithm>
#include <cmath>
#include "iui/core/app/dispatcher.hpp"
#include "iui/core/controls/basic/basic.hpp"
#include "iui/core/controls/overlays/overlays.hpp"
#include "iui/core/layout/text_layout/text_layout.hpp"

namespace iui {

DockHeaderButton::DockHeaderButton(std::string icon_name, std::string, std::function<void()> on_click)
    : icon_name_(std::move(icon_name)), on_click_(std::move(on_click)) {
    set_focusable(false);
    pointer_released.connect([this](PointerEventArgs& e) {
        if (enabled() && e.is_primary() && on_click_) { on_click_(); e.handled = true; }
    });
}

void DockHeaderButton::render(DrawingContext& dc) {
    if (is_pointer_over()) dc.fill_rect(bounds(), ProTheme::hover, 1.f, 3.f);
    Rect ib{bounds().x + 4.f, bounds().y + 4.f, std::max(0.f, bounds().width - 8.f), std::max(0.f, bounds().height - 8.f)};
    Icons::draw(dc, icon_name_, ib, ProTheme::text);
}

void DockGrip::render(DrawingContext& dc) {
    Icons::draw(dc, "grip", bounds(), ProTheme::subtle_text);
}

DockTab::DockTab(Docker& docker, bool active, std::function<void()> on_activate, std::function<void()> on_float)
    : docker_(&docker), active_(active), on_activate_(std::move(on_activate)), on_float_(std::move(on_float)) {
    set_focusable(false);
    pointer_pressed.connect([this](PointerEventArgs& e) {
        if (!e.is_primary()) return;
        if (e.click_count >= 2 && on_float_) on_float_();
        else if (on_activate_) on_activate_();
        e.handled = true;
    });
}

Size DockTab::measure_core(Size) {
    float w = TextLayoutEngine::measure_width(docker_->title(), {"Segoe UI", 12.f}) + 20.f;
    return {std::max(60.f, w), DockHost::kHeaderHeight};
}

void DockTab::render(DrawingContext& dc) {
    Color bg = active_ ? ProTheme::white : (is_pointer_over() ? ProTheme::hover : ProTheme::panel_dark);
    dc.fill_rect(bounds(), bg);
    if (active_) dc.fill_rect({bounds().x, bounds().y, bounds().width, 2.f}, ProTheme::accent);
    dc.text_in_box(bounds(), docker_->title(), ProTheme::text, 12.f, 8.f, false, active_ ? 600.f : 400.f);
}

DockTabStrip::DockTabStrip(DockManager& manager, DockGroup& group) {
    add_child(std::make_unique<DockGrip>());
    for (Docker* d : group.dockers) {
        bool active = (group.active == d);
        add_child(std::make_unique<DockTab>(
            *d, active,
            [&manager, id = d->id()] { manager.activate(id); },
            [&manager, id = d->id()] { manager.float_docker(id, {120, 120, 420, 520}); }));
    }
    if (group.active) {
        std::string aid = group.active->id();
        add_child(std::make_unique<DockHeaderButton>(
            group.rolled_up ? "chevron-down" : "chevron-up", "Roll up",
            [&manager, aid] { manager.toggle_roll_up(aid); }));
        add_child(std::make_unique<DockHeaderButton>(
            "close", "Close",
            [&manager, aid] { manager.close(aid); }));
    }
}

Size DockTabStrip::measure_core(Size available) {
    for (auto& c : children()) c->measure(available);
    return {is_finite(available.width) ? available.width : 200.f, DockHost::kHeaderHeight};
}

void DockTabStrip::arrange_core(const Rect& r) {
    float x = r.x;
    for (auto& c : children()) {
        Size d = c->desired_size();
        c->arrange({x, r.y + std::max(0.f, (r.height - d.height) * 0.5f), d.width, d.height});
        x += d.width + 2.f;
    }
}

void DockTabStrip::render(DrawingContext& dc) {
    dc.fill_rect(bounds(), ProTheme::panel_dark);
    dc.fill_rect({bounds().x, bounds().bottom() - 1.f, bounds().width, 1.f}, ProTheme::border);
}

DockCollapsedStrip::DockCollapsedStrip(DockManager& manager, DockSide side)
    : manager_(&manager), side_(side) {
    for (const auto& g : manager.site(side).groups) {
        for (Docker* d : g->dockers) {
            auto btn = std::make_unique<Button>(d->title());
            std::string id = d->id();
            btn->clicked.connect([&manager, id] { manager.activate(id); });
            add_child(std::move(btn));
        }
    }
}

Size DockCollapsedStrip::measure_core(Size available) {
    for (auto& c : children()) c->measure(available);
    bool vert = (side_ == DockSide::Left || side_ == DockSide::Right);
    return vert ? Size{manager_->collapsed_size, is_finite(available.height) ? available.height : 200.f}
                : Size{is_finite(available.width) ? available.width : 200.f, manager_->collapsed_size};
}

void DockCollapsedStrip::arrange_core(const Rect& r) {
    bool vert = (side_ == DockSide::Left || side_ == DockSide::Right);
    float pos = vert ? r.y : r.x;
    for (auto& c : children()) {
        if (vert) { c->arrange({r.x, pos, r.width, 60.f}); pos += 62.f; }
        else { c->arrange({pos, r.y, 80.f, r.height}); pos += 82.f; }
    }
}

void DockCollapsedStrip::render(DrawingContext& dc) {
    dc.fill_rect(bounds(), ProTheme::panel_dark);
    dc.stroke_rect(bounds(), ProTheme::border, 1.f);
}

namespace {
/// The root of a floating docker's tool window: a slim bar with a Dock button (back to where the docker was), and the
/// docker's content filling the rest.
class FloatFrame final : public Visual {
public:
    static constexpr float kBar = 26.f;
    explicit FloatFrame(std::function<void()> on_dock) {
        dock_ = add_child(std::make_unique<Button>("Dock"));
        ToolTipService::set_tooltip(*dock_, "Dock it back where it was");
        dock_->clicked.connect(std::move(on_dock));
    }
    void render(DrawingContext& dc) override {
        dc.fill_rect(bounds(), 0xFFF3F4F6u);
        dc.fill_rect({bounds().x, bounds().y, bounds().width, kBar}, 0xFFE6E8EBu);
    }
    Button* dock_button() const { return dock_; }
protected:
    Size measure_core(Size a) override {
        for (auto& ch : children()) ch->measure(ch.get() == dock_ ? Size{80.f, kBar} : Size{a.width, std::isfinite(a.height) ? std::max(0.f, a.height - kBar) : a.height});
        return {std::isfinite(a.width) ? a.width : 280.f, std::isfinite(a.height) ? a.height : 360.f};
    }
    void arrange_core(const Rect& r) override {
        for (auto& ch : children()) {
            if (ch.get() == dock_) ch->arrange({r.right() - 62.f, r.y + 2.f, 58.f, kBar - 4.f});
            else ch->arrange({r.x, r.y + kBar, r.width, std::max(0.f, r.height - kBar)});
        }
    }
private:
    Button* dock_ = nullptr;
};
} // namespace

DockHost::DockHost(DockManager& manager) : manager_(&manager) {
    layout_conn_ = manager_->layout_changed.connect([this] { rebuild(); });
    float_open_conn_ = manager_->float_opened.connect([this](const FloatingDocker& f) {
        if (!f.docker) return;
        WindowOptions wo;
        wo.kind = WindowKind::Tool;
        wo.startup_location = WindowStartupLocation::Manual;
        wo.position = std::make_pair(f.bounds.left, f.bounds.top);
        wo.owner = window();   // stays above the app, minimises with it
        auto w = std::make_unique<Window>(f.docker->title(), std::max(160, f.bounds.width()), std::max(120, f.bounds.height()), wo);
        std::string id = f.docker->id();
        w->frame_changed.connect([this, id](WindowFrameChange ch) {
            if (ch == WindowFrameChange::MoveSizeEnded) {
                if (auto* d = manager_->get(id)) {
                    auto it = float_windows_.find(d);
                    if (it != float_windows_.end()) manager_->update_float_bounds(id, it->second->screen_bounds());
                }
            }
        });
        // Its close box closes the docker (the content comes back to the host). The window cannot go away inside its own
        // closing event, so the manager closes it from the app window's queue.
        w->closing.connect([this, id](CloseArgs& a) {
            if (closing_float_) return;
            a.cancel = true;
            auto close_it = [this, id] { if (auto* d = manager_->get(id); d && d->is_floating()) manager_->close(id); };
            if (auto* host_window = window(); host_window && host_window->dispatcher()) host_window->dispatcher()->post(close_it);
            else close_it();
        });
        // A content the host owns moves into the tool window while the docker floats (and back when it docks).
        Visual* content = f.docker->content();
        if (content && content->parent() == this) {
            auto frame = std::make_unique<FloatFrame>([this, id] {
                auto redock = [this, id] { if (auto* d = manager_->get(id); d && d->is_floating()) manager_->redock(id); };
                if (auto* host_window = window(); host_window && host_window->dispatcher()) host_window->dispatcher()->post(redock);
                else redock();
            });
            auto owned = remove_child(content);
            owned_.erase(std::remove(owned_.begin(), owned_.end(), content), owned_.end());
            content->set_visible(true);
            frame->add_child(std::move(owned));
            w->set_content(std::move(frame));
        }
        w->show();
        float_windows_[f.docker] = std::move(w);
    });
    float_close_conn_ = manager_->float_closed.connect([this](const FloatingDocker& f) {
        auto it = float_windows_.find(f.docker);
        if (it != float_windows_.end()) {
            Visual* content = f.docker ? f.docker->content() : nullptr;
            if (content && content->parent() && content->parent() == it->second->content()) {
                adopt(content->parent()->remove_child(content));
            }
            closing_float_ = true;
            it->second->close();
            closing_float_ = false;
            float_windows_.erase(it);
        }
    });
    rebuild();
}

DockHost::~DockHost() {
    if (manager_) {
        manager_->layout_changed.disconnect(layout_conn_);
        manager_->float_opened.disconnect(float_open_conn_);
        manager_->float_closed.disconnect(float_close_conn_);
    }
}

void DockHost::set_center(Visual* v) {
    if (center_ == v) return;
    center_ = v;
    rebuild();
}

Visual* DockHost::set_center(std::unique_ptr<Visual> v) {
    Visual* raw = add_child(std::move(v));
    owned_.push_back(raw);
    center_ = raw;
    rebuild();
    return raw;
}

Visual* DockHost::adopt(std::unique_ptr<Visual> content) {
    Visual* raw = add_child(std::move(content));
    owned_.push_back(raw);
    raw->set_visible(false);   // shown by arrange_core when its docker is active
    invalidate_arrange();
    return raw;
}

void DockHost::rebuild() {
    for (Visual* strip : strips_) remove_child(strip);
    strips_.clear();
    for (DockSide side : {DockSide::Left, DockSide::Right, DockSide::Top, DockSide::Bottom}) {
        const auto& site = manager_->site(side);
        if (!site.is_visible()) continue;
        if (site.collapsed) {
            strips_.push_back(add_child(std::make_unique<DockCollapsedStrip>(*manager_, side)));
        } else {
            for (const auto& g : site.groups) {
                strips_.push_back(add_child(std::make_unique<DockTabStrip>(*manager_, *g)));
            }
        }
    }
    invalidate_measure();
    invalidate_arrange();
    invalidate_render();
}

Size DockHost::measure_core(Size available) {
    for (Visual* c : strips_) c->measure(available);
    if (center_) center_->measure(available);
    return {is_finite(available.width) ? available.width : 800.f,
            is_finite(available.height) ? available.height : 600.f};
}

void DockHost::arrange_core(const Rect& r) {
    site_rects_.clear();
    float l = r.x, t = r.y, rr = r.right(), b = r.bottom();

    auto reserve_side = [&](DockSide side) {
        const auto& s = manager_->site(side);
        if (!s.is_visible()) return;
        float dim = s.collapsed ? manager_->collapsed_size : s.size;
        Rect panel{}, split{};
        switch (side) {
            case DockSide::Left:
                panel = {l, t, dim, std::max(0.f, b - t)};
                split = {l + dim, t, kSplitterSize, std::max(0.f, b - t)};
                l += dim + (s.collapsed ? 0.f : kSplitterSize);
                break;
            case DockSide::Right:
                rr -= dim;
                panel = {rr, t, dim, std::max(0.f, b - t)};
                split = {rr - kSplitterSize, t, kSplitterSize, std::max(0.f, b - t)};
                if (!s.collapsed) rr -= kSplitterSize;
                break;
            case DockSide::Top:
                panel = {l, t, std::max(0.f, rr - l), dim};
                split = {l, t + dim, std::max(0.f, rr - l), kSplitterSize};
                t += dim + (s.collapsed ? 0.f : kSplitterSize);
                break;
            case DockSide::Bottom:
                b -= dim;
                panel = {l, b, std::max(0.f, rr - l), dim};
                split = {l, b - kSplitterSize, std::max(0.f, rr - l), kSplitterSize};
                if (!s.collapsed) b -= kSplitterSize;
                break;
        }
        site_rects_.push_back({side, panel, s.collapsed ? Rect{} : split});
    };

    reserve_side(DockSide::Left);
    reserve_side(DockSide::Right);
    reserve_side(DockSide::Top);
    reserve_side(DockSide::Bottom);

    // Adopted contents show only where a group's active tab has them (set below).
    std::vector<Visual*> shown;
    std::size_t child_idx = 0;
    for (const auto& sl : site_rects_) {
        const auto& site = manager_->site(sl.side);
        if (site.collapsed) {
            if (child_idx < strips_.size()) strips_[child_idx++]->arrange(sl.panel_rect);
            continue;
        }
        bool horiz_stack = (sl.side == DockSide::Top || sl.side == DockSide::Bottom);
        float total_w = 0.f;
        for (const auto& g : site.groups) total_w += g->rolled_up ? 0.f : g->weight;
        float pos = horiz_stack ? sl.panel_rect.x : sl.panel_rect.y;
        float avail = horiz_stack ? sl.panel_rect.width : sl.panel_rect.height;
        for (const auto& g : site.groups) {
            float len = g->rolled_up ? kHeaderHeight
                                     : (total_w > 0.f ? avail * (g->weight / total_w) : avail);
            Rect gr = horiz_stack ? Rect{pos, sl.panel_rect.y, len, sl.panel_rect.height}
                                  : Rect{sl.panel_rect.x, pos, sl.panel_rect.width, len};
            if (child_idx < strips_.size()) {
                strips_[child_idx++]->arrange({gr.x, gr.y, gr.width, kHeaderHeight});
            }
            if (!g->rolled_up && g->active && g->active->content()) {
                Rect body{gr.x, gr.y + kHeaderHeight, gr.width, std::max(0.f, gr.height - kHeaderHeight)};
                Visual* content = g->active->content();
                if (content->parent() == this) { content->set_visible(true); shown.push_back(content); }
                content->measure({body.width, body.height});
                content->arrange(body);
            }
            pos += len;
        }
    }

    for (Visual* o : owned_)
        if (o != center_ && std::find(shown.begin(), shown.end(), o) == shown.end()) o->set_visible(false);
    if (center_) {
        Rect cr{l, t, std::max(0.f, rr - l), std::max(0.f, b - t)};
        center_->measure({cr.width, cr.height});
        center_->arrange(cr);
    }
}

void DockHost::render(DrawingContext& dc) {
    for (const auto& sl : site_rects_) {
        dc.fill_rect(sl.panel_rect, site_background);
        if (!sl.splitter_rect.is_empty()) dc.fill_rect(sl.splitter_rect, splitter_color);
        const auto& site = manager_->site(sl.side);
        if (!site.collapsed) {
            for (const auto& g : site.groups) {
                // Contents that are children draw with the tree; others (raw pointers from elsewhere) are drawn here.
                if (!g->rolled_up && g->active && g->active->content() && g->active->content()->parent() != this) {
                    g->active->content()->render(dc);
                }
            }
        }
    }
    if (center_ && center_->parent() != this) center_->render(dc);
}

} // namespace iui
