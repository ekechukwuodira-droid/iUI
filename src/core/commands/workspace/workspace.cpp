// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/commands/workspace/workspace.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include "iui/core/base/json.hpp"

namespace iui {

void Workspace::set_shortcut(const std::string& table, const KeyChord& chord, const std::string& command_id) {
    shortcut_overrides[table][chord.to_string()] = command_id;
}

std::string Workspace::to_json() const {
    JsonValue root = JsonValue::object();
    root["Name"] = name;
    root["Version"] = version;

    JsonValue sc = JsonValue::object();
    for (const auto& [tbl, map] : shortcut_overrides) {
        JsonValue to = JsonValue::object();
        for (const auto& [chord, cmd] : map) to[chord] = cmd;
        sc[tbl] = std::move(to);
    }
    root["ShortcutOverrides"] = std::move(sc);

    JsonValue tbs = JsonValue::array();
    for (const auto& tb : toolbars) {
        JsonValue o = JsonValue::object();
        o["Id"] = tb.id;
        o["Title"] = tb.title;
        o["Visible"] = tb.visible;
        JsonValue items = JsonValue::array();
        for (const auto& item : tb.items) items.push_back(item);
        o["Items"] = std::move(items);
        tbs.push_back(std::move(o));
    }
    root["Toolbars"] = std::move(tbs);

    if (dock_layout.has_value()) root["DockLayout"] = *dock_layout;

    JsonValue sets = JsonValue::object();
    for (const auto& [k, v] : settings) sets[k] = v;
    root["Settings"] = std::move(sets);

    return root.dump(2);
}

Workspace Workspace::from_json(std::string_view json) {
    Workspace ws;
    auto parsed = JsonValue::parse(json);
    if (!parsed || !parsed->is_object()) return ws;
    if (const auto* n = parsed->find("Name")) ws.name = n->as_string("Default");
    if (const auto* v = parsed->find("Version")) ws.version = v->as_int(1);
    if (const auto* sc = parsed->find("ShortcutOverrides"); sc && sc->is_object()) {
        for (const auto& [tbl, to] : sc->as_object()) {
            if (!to.is_object()) continue;
            for (const auto& [chord, cmd] : to.as_object()) {
                ws.shortcut_overrides[tbl][chord] = cmd.as_string();
            }
        }
    }
    if (const auto* tbs = parsed->find("Toolbars"); tbs && tbs->is_array()) {
        for (const auto& o : tbs->as_array()) {
            ToolbarDefinition tb;
            if (const auto* id = o.find("Id")) tb.id = id->as_string();
            if (const auto* title = o.find("Title")) tb.title = title->as_string();
            if (const auto* vis = o.find("Visible")) tb.visible = vis->as_bool(true);
            if (const auto* items = o.find("Items"); items && items->is_array()) {
                for (const auto& it : items->as_array()) tb.items.push_back(it.as_string());
            }
            ws.toolbars.push_back(std::move(tb));
        }
    }
    if (const auto* dl = parsed->find("DockLayout"); dl && dl->is_string()) {
        ws.dock_layout = dl->as_string();
    }
    if (const auto* sets = parsed->find("Settings"); sets && sets->is_object()) {
        for (const auto& [k, val] : sets->as_object()) ws.settings[k] = val.as_string();
    }
    return ws;
}

WorkspaceManager::WorkspaceManager(ShortcutDispatcher& dispatcher, std::string folder)
    : dispatcher_(&dispatcher), folder_(std::move(folder)) {}

void WorkspaceManager::capture_defaults() {
    defaults_.clear();
    for (const auto& [k, tbl] : dispatcher_->tables()) {
        defaults_.emplace(tbl.name(), tbl.clone());
    }
}

void WorkspaceManager::apply(Workspace workspace) {
    current_ = std::move(workspace);
    for (const auto& [name, tbl] : defaults_) {
        dispatcher_->replace_table(tbl.clone());
    }
    for (const auto& [table_name, overrides] : current_.shortcut_overrides) {
        auto& tbl = dispatcher_->table(table_name);
        for (const auto& [chord_text, cmd_id] : overrides) {
            KeyChord chord;
            if (!KeyChord::try_parse(chord_text, chord)) continue;
            if (cmd_id.empty()) tbl.unbind(chord);
            else tbl.bind(chord, cmd_id);
        }
    }
    if (current_.toolbars.empty() && !default_toolbars.empty()) {
        current_.toolbars = default_toolbars;
    }
    workspace_applied.emit();
}

void WorkspaceManager::assign_shortcut(const std::string& table, const KeyChord& chord, const std::string& command_id) {
    dispatcher_->table(table).bind(chord, command_id);
    current_.set_shortcut(table, chord, command_id);
}

void WorkspaceManager::remove_shortcut(const std::string& table, const KeyChord& chord) {
    dispatcher_->table(table).unbind(chord);
    current_.set_shortcut(table, chord, "");
}

std::string WorkspaceManager::sanitize(std::string_view name) {
    if (name.empty()) return "Workspace";
    std::string out;
    out.reserve(name.size());
    for (char c : name) {
        if (c == '<' || c == '>' || c == ':' || c == '"' || c == '/' || c == '\\' || c == '|' || c == '?' || c == '*')
            out.push_back('_');
        else
            out.push_back(c);
    }
    return out;
}

std::vector<std::string> WorkspaceManager::available() const {
    std::vector<std::string> names;
    if (folder_.empty() || !std::filesystem::exists(folder_)) return names;
    for (const auto& entry : std::filesystem::directory_iterator(folder_)) {
        if (entry.is_regular_file() && entry.path().extension() == ".json") {
            names.push_back(entry.path().stem().string());
        }
    }
    std::sort(names.begin(), names.end());
    return names;
}

void WorkspaceManager::save(const Workspace* workspace) const {
    const Workspace& ws = workspace ? *workspace : current_;
    if (folder_.empty()) return;
    std::filesystem::create_directories(folder_);
    auto path = std::filesystem::path(folder_) / (sanitize(ws.name) + ".json");
    std::ofstream ofs(path, std::ios::binary);
    ofs << ws.to_json();
}

Workspace WorkspaceManager::load(const std::string& name) const {
    Workspace fallback;
    fallback.name = name;
    if (folder_.empty()) return fallback;
    auto path = std::filesystem::path(folder_) / (sanitize(name) + ".json");
    if (!std::filesystem::exists(path)) return fallback;
    std::ifstream ifs(path, std::ios::binary);
    std::ostringstream ss;
    ss << ifs.rdbuf();
    return Workspace::from_json(ss.str());
}

void WorkspaceManager::reset_to_defaults() {
    Workspace clean;
    clean.name = current_.name;
    apply(std::move(clean));
}

} // namespace iui
