// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "iui/core/base/event.hpp"
#include "iui/core/base/geometry.hpp"
#include "iui/core/visual/visual.hpp"
#include "iui/core/window/window.hpp"

namespace iui {

enum class DockSide { Left = 0, Top = 1, Right = 2, Bottom = 3 };

/// Where a docker was: a side/group/tab position, or a floating rectangle in screen pixels.
struct DockLocation {
    DockSide side = DockSide::Right;
    int group_index = 0;
    int tab_index = 0;
    std::optional<PixelRect> float_bounds;
};

/// A dockable panel (Properties, Objects, Align & Distribute, ...).
class Docker {
public:
    Docker(std::string id, std::string title, Visual* content);

    const std::string& id() const { return id_; }
    const std::string& title() const { return title_; }
    void set_title(std::string t) { title_ = std::move(t); }
    Visual* content() const { return content_; }
    DockSide default_side = DockSide::Right;
    bool is_open() const { return is_open_; }
    bool is_floating() const { return is_floating_; }
    const std::optional<DockLocation>& last_location() const { return last_location_; }

private:
    friend class DockManager;
    std::string id_;
    std::string title_;
    Visual* content_ = nullptr;
    bool is_open_ = false;
    bool is_floating_ = false;
    std::optional<DockLocation> last_location_;
};

struct DockGroup {
    DockSide side = DockSide::Right;
    std::vector<Docker*> dockers;
    Docker* active = nullptr;
    float weight = 1.f;
    bool rolled_up = false;
};

struct DockSite {
    DockSide side = DockSide::Right;
    float size = 280.f;
    std::vector<std::unique_ptr<DockGroup>> groups;
    bool collapsed = false;
    bool is_visible() const { return !groups.empty(); }
};

struct FloatingDocker {
    Docker* docker = nullptr;
    PixelRect bounds{};
};

/// Pure docking layout model with JSON round-trip persistence.
class DockManager {
public:
    DockManager();

    float min_site_size = 120.f;
    float max_site_size = 900.f;
    float collapsed_size = 26.f;

    Docker* register_docker(std::unique_ptr<Docker> docker);
    Docker* get(std::string_view id) const;
    std::vector<Docker*> dockers() const;
    DockSite& site(DockSide side);
    const DockSite& site(DockSide side) const;
    const std::vector<FloatingDocker>& floating() const { return floating_; }

    DockGroup* group_of(const Docker* d) const;
    std::optional<DockLocation> location_of(const Docker* d) const;

    void set_collapsed(DockSide side, bool collapsed);
    void toggle_collapsed(DockSide side);
    void move_group(DockSide side, int from, DockSide to_side, int to);
    void move_docker(std::string_view id, DockSide side, int group, bool as_tab);
    void dock(std::string_view id, DockSide side, std::optional<int> group_index = std::nullopt,
              bool as_tab = true, std::optional<int> tab_index = std::nullopt);
    FloatingDocker& float_docker(std::string_view id, const PixelRect& bounds);
    void update_float_bounds(std::string_view id, const PixelRect& bounds);
    void redock(std::string_view id);
    void close(std::string_view id);
    void open(std::string_view id);
    void toggle(std::string_view id);
    void activate(std::string_view id);
    void toggle_roll_up(std::string_view id);
    void set_site_size(DockSide side, float size);
    void resize_groups(DockSide side, int index, float delta);

    std::string save_layout() const;
    bool load_layout(std::string_view json);

    Event<> layout_changed;
    Event<const FloatingDocker&> float_opened;
    Event<const FloatingDocker&> float_closed;

private:
    Docker& require(std::string_view id) const;
    void detach(Docker* d);
    static std::string norm_id(std::string_view id);

    std::map<std::string, std::unique_ptr<Docker>> dockers_;
    std::map<DockSide, DockSite> sites_;
    std::vector<FloatingDocker> floating_;
};

} // namespace iui
