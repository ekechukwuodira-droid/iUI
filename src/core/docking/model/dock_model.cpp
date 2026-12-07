// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/docking/model/dock_model.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <stdexcept>
#include "iui/core/base/json.hpp"

namespace iui {

Docker::Docker(std::string id, std::string title, Visual* content)
    : id_(std::move(id)), title_(title.empty() ? id_ : std::move(title)), content_(content) {
    if (id_.empty()) throw std::invalid_argument("Docker id is required.");
    if (!content_) throw std::invalid_argument("Docker content is required.");
}

DockManager::DockManager() {
    for (DockSide s : {DockSide::Left, DockSide::Top, DockSide::Right, DockSide::Bottom}) {
        DockSite ds;
        ds.side = s;
        ds.size = (s == DockSide::Left || s == DockSide::Right) ? 280.f : 180.f;
        sites_.emplace(s, std::move(ds));
    }
}

std::string DockManager::norm_id(std::string_view id) {
    std::string out(id.size(), '\0');
    for (std::size_t i = 0; i < id.size(); ++i)
        out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(id[i])));
    return out;
}

Docker* DockManager::register_docker(std::unique_ptr<Docker> docker) {
    if (!docker) throw std::invalid_argument("Docker is null.");
    std::string key = norm_id(docker->id());
    Docker* raw = docker.get();
    dockers_[key] = std::move(docker);
    return raw;
}

Docker* DockManager::get(std::string_view id) const {
    auto it = dockers_.find(norm_id(id));
    return it != dockers_.end() ? it->second.get() : nullptr;
}

std::vector<Docker*> DockManager::dockers() const {
    std::vector<Docker*> out;
    out.reserve(dockers_.size());
    for (const auto& [k, v] : dockers_) out.push_back(v.get());
    return out;
}

DockSite& DockManager::site(DockSide s) { return sites_.at(s); }
const DockSite& DockManager::site(DockSide s) const { return sites_.at(s); }

Docker& DockManager::require(std::string_view id) const {
    Docker* d = get(id);
    if (!d) throw std::out_of_range("No docker '" + std::string(id) + "'.");
    return *d;
}

DockGroup* DockManager::group_of(const Docker* d) const {
    for (const auto& [s, site] : sites_) {
        for (const auto& g : site.groups) {
            if (std::find(g->dockers.begin(), g->dockers.end(), d) != g->dockers.end()) return g.get();
        }
    }
    return nullptr;
}

std::optional<DockLocation> DockManager::location_of(const Docker* d) const {
    if (!d) return std::nullopt;
    if (DockGroup* g = group_of(d)) {
        const auto& site = sites_.at(g->side);
        int gi = 0;
        for (; gi < static_cast<int>(site.groups.size()); ++gi) {
            if (site.groups[static_cast<std::size_t>(gi)].get() == g) break;
        }
        int ti = static_cast<int>(std::find(g->dockers.begin(), g->dockers.end(), d) - g->dockers.begin());
        return DockLocation{g->side, gi, ti, std::nullopt};
    }
    for (const auto& f : floating_) {
        if (f.docker == d) return DockLocation{d->default_side, -1, -1, f.bounds};
    }
    return std::nullopt;
}

void DockManager::detach(Docker* d) {
    if (DockGroup* g = group_of(d)) {
        auto it = std::find(g->dockers.begin(), g->dockers.end(), d);
        int idx = static_cast<int>(it - g->dockers.begin());
        if (it != g->dockers.end()) g->dockers.erase(it);
        if (g->active == d) {
            g->active = g->dockers.empty() ? nullptr : g->dockers[static_cast<std::size_t>(std::min(idx, static_cast<int>(g->dockers.size()) - 1))];
        }
        if (g->dockers.empty()) {
            auto& gs = sites_.at(g->side).groups;
            gs.erase(std::remove_if(gs.begin(), gs.end(), [g](const auto& p) { return p.get() == g; }), gs.end());
        }
    }
    for (auto it = floating_.begin(); it != floating_.end(); ++it) {
        if (it->docker == d) {
            FloatingDocker closed = *it;
            floating_.erase(it);
            d->is_floating_ = false;
            float_closed.emit(closed);
            break;
        }
    }
}

void DockManager::set_collapsed(DockSide s, bool collapsed) {
    if (sites_.at(s).collapsed == collapsed) return;
    sites_.at(s).collapsed = collapsed;
    layout_changed.emit();
}

void DockManager::toggle_collapsed(DockSide s) { set_collapsed(s, !sites_.at(s).collapsed); }

void DockManager::move_group(DockSide s, int from, DockSide to_side, int to) {
    auto& src = sites_.at(s).groups;
    if (from < 0 || from >= static_cast<int>(src.size())) return;
    auto g = std::move(src[static_cast<std::size_t>(from)]);
    src.erase(src.begin() + from);
    auto& dst = sites_.at(to_side).groups;
    if (s == to_side && to > from) --to;
    g->side = to_side;
    int pos = std::clamp(to, 0, static_cast<int>(dst.size()));
    dst.insert(dst.begin() + pos, std::move(g));
    sites_.at(to_side).collapsed = false;
    layout_changed.emit();
}

void DockManager::move_docker(std::string_view id, DockSide s, int group, bool as_tab) {
    Docker& d = require(id);
    DockGroup* from = group_of(&d);
    auto index_of = [&](DockSide side, DockGroup* g) -> int {
        const auto& gs = sites_.at(side).groups;
        for (int i = 0; i < static_cast<int>(gs.size()); ++i)
            if (gs[static_cast<std::size_t>(i)].get() == g) return i;
        return -1;
    };
    if (!as_tab && from && from->dockers.size() == 1 && from->side == s) {
        move_group(s, index_of(s, from), s, group);
        return;
    }
    auto& dst_groups = sites_.at(s).groups;
    if (as_tab && from && group >= 0 && group < static_cast<int>(dst_groups.size()) &&
        dst_groups[static_cast<std::size_t>(group)].get() == from) {
        return;
    }
    DockGroup* target = (as_tab && group >= 0 && group < static_cast<int>(dst_groups.size()))
        ? dst_groups[static_cast<std::size_t>(group)].get() : nullptr;
    int at = group;
    if (!as_tab && from && from->side == s && from->dockers.size() == 1 && index_of(s, from) < group) --at;
    detach(&d);
    if (target) {
        dock(id, s, index_of(s, target), true);
        return;
    }
    dock(id, s, std::clamp(at, 0, static_cast<int>(sites_.at(s).groups.size())), false);
}

void DockManager::dock(std::string_view id, DockSide s, std::optional<int> group_index,
                       bool as_tab, std::optional<int> tab_index) {
    Docker& d = require(id);
    detach(&d);
    auto& site = sites_.at(s);
    DockGroup* group = nullptr;
    if (group_index.has_value() && as_tab && *group_index >= 0 && *group_index < static_cast<int>(site.groups.size())) {
        group = site.groups[static_cast<std::size_t>(*group_index)].get();
    } else {
        auto g = std::make_unique<DockGroup>();
        g->side = s;
        group = g.get();
        int at = group_index.has_value() ? std::clamp(*group_index, 0, static_cast<int>(site.groups.size()))
                                         : static_cast<int>(site.groups.size());
        site.groups.insert(site.groups.begin() + at, std::move(g));
    }
    int ti = std::clamp(tab_index.value_or(static_cast<int>(group->dockers.size())), 0, static_cast<int>(group->dockers.size()));
    group->dockers.insert(group->dockers.begin() + ti, &d);
    group->active = &d;
    group->rolled_up = false;
    site.collapsed = false;
    d.is_open_ = true;
    d.is_floating_ = false;
    layout_changed.emit();
}

FloatingDocker& DockManager::float_docker(std::string_view id, const PixelRect& bounds) {
    Docker& d = require(id);
    auto from = location_of(&d);
    detach(&d);
    if (from && !from->float_bounds.has_value()) d.last_location_ = from;
    floating_.push_back({&d, bounds});
    d.is_open_ = true;
    d.is_floating_ = true;
    float_opened.emit(floating_.back());
    layout_changed.emit();
    return floating_.back();
}

void DockManager::update_float_bounds(std::string_view id, const PixelRect& bounds) {
    std::string key = norm_id(id);
    for (auto& f : floating_) {
        if (norm_id(f.docker->id()) == key) { f.bounds = bounds; break; }
    }
}

void DockManager::redock(std::string_view id) {
    Docker& d = require(id);
    if (!d.last_location_ || d.last_location_->float_bounds.has_value()) {
        dock(id, d.default_side);
        return;
    }
    const auto& loc = *d.last_location_;
    dock(id, loc.side, loc.group_index, true, loc.tab_index);
}

void DockManager::close(std::string_view id) {
    Docker& d = require(id);
    if (!d.is_open_) return;
    d.last_location_ = location_of(&d);
    detach(&d);
    d.is_open_ = false;
    d.is_floating_ = false;
    layout_changed.emit();
}

void DockManager::open(std::string_view id) {
    Docker& d = require(id);
    if (d.is_open_) { activate(id); return; }
    if (d.last_location_) {
        if (d.last_location_->float_bounds) { float_docker(id, *d.last_location_->float_bounds); return; }
        dock(id, d.last_location_->side, d.last_location_->group_index, true, d.last_location_->tab_index);
        return;
    }
    std::optional<int> gi = sites_.at(d.default_side).groups.empty() ? std::nullopt : std::optional<int>(0);
    dock(id, d.default_side, gi);
}

void DockManager::toggle(std::string_view id) {
    if (require(id).is_open_) close(id); else open(id);
}

void DockManager::activate(std::string_view id) {
    Docker& d = require(id);
    DockGroup* g = group_of(&d);
    if (!g) return;
    g->active = &d;
    g->rolled_up = false;
    sites_.at(g->side).collapsed = false;
    layout_changed.emit();
}

void DockManager::toggle_roll_up(std::string_view id) {
    DockGroup* g = group_of(&require(id));
    if (!g) return;
    g->rolled_up = !g->rolled_up;
    layout_changed.emit();
}

void DockManager::set_site_size(DockSide s, float sz) {
    float clamped = std::clamp(sz, min_site_size, max_site_size);
    if (std::fabs(sites_.at(s).size - clamped) < 0.01f) return;
    sites_.at(s).size = clamped;
    layout_changed.emit();
}

void DockManager::resize_groups(DockSide s, int index, float delta) {
    auto& gs = sites_.at(s).groups;
    if (index < 0 || index + 1 >= static_cast<int>(gs.size())) return;
    auto& a = *gs[static_cast<std::size_t>(index)];
    auto& b = *gs[static_cast<std::size_t>(index + 1)];
    float total = a.weight + b.weight;
    float na = std::clamp(a.weight + delta, total * 0.1f, total * 0.9f);
    a.weight = na;
    b.weight = total - na;
    layout_changed.emit();
}

std::string DockManager::save_layout() const {
    JsonValue root = JsonValue::object();
    root["Version"] = 1;

    JsonValue sites_arr = JsonValue::array();
    for (const auto& [side, site] : sites_) {
        JsonValue s_obj = JsonValue::object();
        s_obj["Side"] = static_cast<int>(side);
        s_obj["Size"] = site.size;
        s_obj["Collapsed"] = site.collapsed;
        JsonValue groups_arr = JsonValue::array();
        for (const auto& g : site.groups) {
            JsonValue g_obj = JsonValue::object();
            JsonValue d_arr = JsonValue::array();
            for (const Docker* d : g->dockers) d_arr.push_back(d->id());
            g_obj["Dockers"] = std::move(d_arr);
            if (g->active) g_obj["Active"] = g->active->id();
            else g_obj["Active"] = nullptr;
            g_obj["Weight"] = g->weight;
            g_obj["RolledUp"] = g->rolled_up;
            groups_arr.push_back(std::move(g_obj));
        }
        s_obj["Groups"] = std::move(groups_arr);
        sites_arr.push_back(std::move(s_obj));
    }
    root["Sites"] = std::move(sites_arr);

    JsonValue float_arr = JsonValue::array();
    for (const auto& f : floating_) {
        JsonValue f_obj = JsonValue::object();
        f_obj["Id"] = f.docker->id();
        f_obj["Left"] = f.bounds.left;
        f_obj["Top"] = f.bounds.top;
        f_obj["Right"] = f.bounds.right;
        f_obj["Bottom"] = f.bounds.bottom;
        float_arr.push_back(std::move(f_obj));
    }
    root["Floating"] = std::move(float_arr);

    JsonValue closed_arr = JsonValue::array();
    for (const auto& [k, d] : dockers_) {
        if (!d->last_location_) continue;
        JsonValue l_obj = JsonValue::object();
        l_obj["Id"] = d->id();
        l_obj["Side"] = static_cast<int>(d->last_location_->side);
        l_obj["Group"] = d->last_location_->group_index;
        l_obj["Tab"] = d->last_location_->tab_index;
        if (d->last_location_->float_bounds) {
            JsonValue fb = JsonValue::array();
            fb.push_back(d->last_location_->float_bounds->left);
            fb.push_back(d->last_location_->float_bounds->top);
            fb.push_back(d->last_location_->float_bounds->right);
            fb.push_back(d->last_location_->float_bounds->bottom);
            l_obj["Float"] = std::move(fb);
        } else {
            l_obj["Float"] = nullptr;
        }
        closed_arr.push_back(std::move(l_obj));
    }
    root["Closed"] = std::move(closed_arr);
    return root.dump(2);
}

bool DockManager::load_layout(std::string_view json) {
    if (json.empty()) return false;
    auto parsed = JsonValue::parse(json);
    if (!parsed || !parsed->is_object()) return false;

    auto existing_floats = floating_;
    floating_.clear();
    for (const auto& f : existing_floats) float_closed.emit(f);

    for (auto& [s, site] : sites_) { site.groups.clear(); site.collapsed = false; }
    for (auto& [k, d] : dockers_) { d->is_open_ = false; d->is_floating_ = false; }

    if (const auto* sites_val = parsed->find("Sites"); sites_val && sites_val->is_array()) {
        for (const auto& s_obj : sites_val->as_array()) {
            int side_int = s_obj.find("Side") ? s_obj.find("Side")->as_int(2) : 2;
            if (side_int < 0 || side_int > 3) continue;
            DockSide side = static_cast<DockSide>(side_int);
            auto& target = sites_.at(side);
            if (const auto* sz = s_obj.find("Size")) target.size = std::clamp(sz->as_float(target.size), min_site_size, max_site_size);
            if (const auto* col = s_obj.find("Collapsed")) target.collapsed = col->as_bool(false);
            if (const auto* groups_val = s_obj.find("Groups"); groups_val && groups_val->is_array()) {
                for (const auto& g_obj : groups_val->as_array()) {
                    auto g = std::make_unique<DockGroup>();
                    g->side = side;
                    float w = g_obj.find("Weight") ? g_obj.find("Weight")->as_float(1.f) : 1.f;
                    g->weight = w > 0.f ? w : 1.f;
                    g->rolled_up = g_obj.find("RolledUp") ? g_obj.find("RolledUp")->as_bool(false) : false;
                    if (const auto* ds = g_obj.find("Dockers"); ds && ds->is_array()) {
                        for (const auto& dv : ds->as_array()) {
                            if (Docker* d = get(dv.as_string()); d && !d->is_open_) {
                                g->dockers.push_back(d);
                                d->is_open_ = true;
                            }
                        }
                    }
                    if (g->dockers.empty()) continue;
                    std::string active_id = g_obj.find("Active") ? g_obj.find("Active")->as_string() : "";
                    g->active = g->dockers.front();
                    for (Docker* d : g->dockers) {
                        if (norm_id(d->id()) == norm_id(active_id)) { g->active = d; break; }
                    }
                    target.groups.push_back(std::move(g));
                }
            }
        }
    }

    if (const auto* closed_val = parsed->find("Closed"); closed_val && closed_val->is_array()) {
        for (const auto& l_obj : closed_val->as_array()) {
            std::string id = l_obj.find("Id") ? l_obj.find("Id")->as_string() : "";
            Docker* d = get(id);
            if (!d) continue;
            int side_int = l_obj.find("Side") ? l_obj.find("Side")->as_int(2) : 2;
            DockLocation loc;
            loc.side = (side_int >= 0 && side_int <= 3) ? static_cast<DockSide>(side_int) : DockSide::Right;
            loc.group_index = l_obj.find("Group") ? l_obj.find("Group")->as_int(0) : 0;
            loc.tab_index = l_obj.find("Tab") ? l_obj.find("Tab")->as_int(0) : 0;
            if (const auto* fb = l_obj.find("Float"); fb && fb->is_array() && fb->as_array().size() == 4) {
                const auto& a = fb->as_array();
                loc.float_bounds = PixelRect{a[0].as_int(), a[1].as_int(), a[2].as_int(), a[3].as_int()};
            }
            d->last_location_ = loc;
        }
    }

    if (const auto* float_val = parsed->find("Floating"); float_val && float_val->is_array()) {
        for (const auto& f_obj : float_val->as_array()) {
            std::string id = f_obj.find("Id") ? f_obj.find("Id")->as_string() : "";
            Docker* d = get(id);
            if (!d || d->is_open_) continue;
            PixelRect r{
                f_obj.find("Left") ? f_obj.find("Left")->as_int() : 0,
                f_obj.find("Top") ? f_obj.find("Top")->as_int() : 0,
                f_obj.find("Right") ? f_obj.find("Right")->as_int() : 300,
                f_obj.find("Bottom") ? f_obj.find("Bottom")->as_int() : 400
            };
            float_docker(d->id(), r);
        }
    }

    layout_changed.emit();
    return true;
}

} // namespace iui
