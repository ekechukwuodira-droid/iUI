// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/styling/templates/templates.hpp"
#include <cctype>
#include <mutex>

namespace iui {

namespace {
std::string lower_str(const std::string& s) {
    std::string out = s;
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

std::mutex g_vsm_mutex;
std::unordered_map<const Visual*, std::unordered_map<std::string, std::shared_ptr<VisualStateGroup>>> g_vsm_groups;
std::unordered_map<const Visual*, std::unordered_map<std::string, std::string>> g_vsm_active;

std::mutex g_tm_mutex;
std::unordered_map<const Control*, std::unordered_map<std::string, Visual*>> g_tm_parts;
} // namespace

bool Style::applies_to(const Visual& v) const {
    return !target_type.has_value() || *target_type == std::type_index(typeid(v));
}

void Style::apply(Visual& v) const {
    if (!applies_to(v)) return;
    if (based_on) based_on->apply(v);
    for (const auto& s : setters) {
        if (s.custom_apply) s.custom_apply(v);
        else if (s.property) v.set_value(s.property, s.value);
    }
}

VisualStateGroup& VisualStateGroup::add(std::string state_name, std::function<void(Visual&)> apply_fn) {
    states_[lower_str(state_name)] = std::move(apply_fn);
    return *this;
}

bool VisualStateGroup::apply(Visual& target, const std::string& state_name) {
    auto it = states_.find(lower_str(state_name));
    if (it == states_.end()) return false;
    if (it->second) it->second(target);
    current_state_ = state_name;
    state_changed.emit();
    return true;
}

void VisualStateManager::set_groups(Visual& control, std::vector<std::shared_ptr<VisualStateGroup>> groups) {
    std::lock_guard<std::mutex> lock(g_vsm_mutex);
    auto& map = g_vsm_groups[&control];
    for (auto& g : groups) {
        if (g) map[g->name()] = std::move(g);
    }
}

bool VisualStateManager::go_to_state(Visual& control, const std::string& state_name, bool) {
    std::vector<std::shared_ptr<VisualStateGroup>> groups_copy;
    {
        std::lock_guard<std::mutex> lock(g_vsm_mutex);
        auto it = g_vsm_groups.find(&control);
        if (it != g_vsm_groups.end()) {
            for (const auto& [k, g] : it->second) groups_copy.push_back(g);
        }
    }
    for (auto& g : groups_copy) {
        if (g->apply(control, state_name)) {
            std::lock_guard<std::mutex> lock(g_vsm_mutex);
            g_vsm_active[&control][g->name()] = state_name;
            return true;
        }
    }
    std::lock_guard<std::mutex> lock(g_vsm_mutex);
    g_vsm_active[&control]["default"] = state_name;
    return true;
}

std::optional<std::string> VisualStateManager::get_current_state(const Visual& control, const std::string& group_name) {
    std::lock_guard<std::mutex> lock(g_vsm_mutex);
    auto it = g_vsm_active.find(&control);
    if (it == g_vsm_active.end()) return std::nullopt;
    const auto& map = it->second;
    if (!group_name.empty()) {
        auto git = map.find(group_name);
        if (git != map.end()) return git->second;
    }
    auto dit = map.find("default");
    if (dit != map.end()) return dit->second;
    if (!map.empty()) return map.begin()->second;
    return std::nullopt;
}

void VisualStateManager::clear(const Visual& control) {
    std::lock_guard<std::mutex> lock(g_vsm_mutex);
    g_vsm_groups.erase(&control);
    g_vsm_active.erase(&control);
}

void TemplateManager::set_part(Control& owner, const std::string& name, Visual* part) {
    if (name.empty() || !part) return;
    std::lock_guard<std::mutex> lock(g_tm_mutex);
    g_tm_parts[&owner][name] = part;
}

Visual* TemplateManager::get_part(const Control& owner, const std::string& name) {
    std::lock_guard<std::mutex> lock(g_tm_mutex);
    auto it = g_tm_parts.find(&owner);
    if (it == g_tm_parts.end()) return nullptr;
    auto pit = it->second.find(name);
    return pit != it->second.end() ? pit->second : nullptr;
}

void TemplateManager::clear(const Control& owner) {
    std::lock_guard<std::mutex> lock(g_tm_mutex);
    g_tm_parts.erase(&owner);
}

ControlTemplate FluentTemplates::default_box_template() {
    return ControlTemplate([](Control& owner) -> std::unique_ptr<Visual> {
        auto rect = std::make_unique<RectangleVisual>();
        rect->fill = ButtonColors::kRest;
        rect->stroke = ButtonColors::kRestBorder;
        rect->corner_radius = UiMetrics::kCornerRadius;
        TemplateManager::set_part(owner, "Root", rect.get());
        return rect;
    });
}

} // namespace iui
