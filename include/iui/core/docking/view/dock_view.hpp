// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#include "iui/core/controls/basic/basic.hpp"
#include "iui/core/docking/model/dock_model.hpp"
#include "iui/core/rendering/icons/icons.hpp"
#include "iui/core/styling/theme/theme.hpp"
#include "iui/core/window/window.hpp"

namespace iui {

/// Small header button (roll-up, collapse, close) inside a dock group header.
class DockHeaderButton final : public Control {
public:
    DockHeaderButton(std::string icon_name, std::string tooltip, std::function<void()> on_click);
    const std::string& icon_name() const { return icon_name_; }
    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size) override { return {22.f, 22.f}; }

private:
    std::string icon_name_;
    std::function<void()> on_click_;
};

/// Drag grip for reordering dock groups.
class DockGrip final : public Control {
public:
    DockGrip() { set_focusable(false); }
    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size) override { return {14.f, 24.f}; }
};

/// One tab representing a Docker inside a DockTabStrip.
class DockTab final : public Control {
public:
    DockTab(Docker& docker, bool active, std::function<void()> on_activate, std::function<void()> on_float);

    Docker& docker() const { return *docker_; }
    bool is_active() const { return active_; }
    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size) override;

private:
    Docker* docker_ = nullptr;
    bool active_ = false;
    std::function<void()> on_activate_;
    std::function<void()> on_float_;
};

/// Horizontal tab strip with roll-up and close controls for a DockGroup.
class DockTabStrip final : public Visual {
public:
    DockTabStrip(DockManager& manager, DockGroup& group);
    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;
    void arrange_core(const Rect& r) override;
};

/// Vertical collapsed strip of docker buttons along a window edge.
class DockCollapsedStrip final : public Visual {
public:
    DockCollapsedStrip(DockManager& manager, DockSide side);
    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;
    void arrange_core(const Rect& r) override;

private:
    DockManager* manager_ = nullptr;
    DockSide side_ = DockSide::Right;
};

/// Hosts a centre visual surrounded by Left/Right/Top/Bottom dock sites, splitters, tabs and floating tool windows.
class DockHost final : public Visual {
public:
    static constexpr float kSplitterSize = 5.f;
    static constexpr float kHeaderHeight = 28.f;

    explicit DockHost(DockManager& manager);
    ~DockHost() override;

    DockManager& manager() { return *manager_; }
    Color site_background = 0xFFF3F4F6u;
    Color header_background = 0xFFE6E8EBu;
    Color splitter_color = 0xFFD5D9DEu;

    Visual* center() const { return center_; }
    /// A center view that lives elsewhere in the tree (drawn and hit-tested by its own parent).
    void set_center(Visual* v);
    /// Takes ownership of the center view: it becomes a child of the host (drawn and hit-tested with it).
    Visual* set_center(std::unique_ptr<Visual> v);
    /// Takes ownership of a docker's content: it becomes a child, shown only while its docker is the active tab of
    /// an open, unrolled group. Returns the content (pass it to the Docker).
    Visual* adopt(std::unique_ptr<Visual> content);
    void rebuild();
    /// The tool window of a floating docker (null when it is docked or closed).
    Window* float_window(const Docker* d) const { auto it = float_windows_.find(const_cast<Docker*>(d)); return it == float_windows_.end() ? nullptr : it->second.get(); }

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;
    void arrange_core(const Rect& r) override;

private:
    struct SiteLayout {
        DockSide side = DockSide::Right;
        Rect panel_rect{};
        Rect splitter_rect{};
    };

    DockManager* manager_ = nullptr;
    Visual* center_ = nullptr;
    int layout_conn_ = 0;
    int float_open_conn_ = 0;
    int float_close_conn_ = 0;
    std::unordered_map<Docker*, std::unique_ptr<Window>> float_windows_;
    bool closing_float_ = false;   // a floating window is being closed by the manager (not by its close box)
    std::vector<SiteLayout> site_rects_;
    std::vector<Visual*> strips_;   // tab strips and collapsed strips, in site order (rebuilt)
    std::vector<Visual*> owned_;    // adopted contents and the owned center (kept across rebuilds)
};

} // namespace iui
