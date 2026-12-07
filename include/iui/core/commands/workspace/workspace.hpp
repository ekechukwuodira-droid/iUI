// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "iui/core/base/event.hpp"
#include "iui/core/commands/core/commands.hpp"

namespace iui {

/// A toolbar definition inside a workspace: ordered command ids, "-" for separators.
struct ToolbarDefinition {
    std::string id;
    std::string title;
    bool visible = true;
    std::vector<std::string> items;
};

/// Named workspace: shortcut overrides on top of defaults, toolbar definitions, dock layout, and settings (JSON).
struct Workspace {
    std::string name = "Default";
    int version = 1;
    /// table -> chord text -> command id; empty command id removes a default binding.
    std::map<std::string, std::map<std::string, std::string>> shortcut_overrides;
    std::vector<ToolbarDefinition> toolbars;
    std::optional<std::string> dock_layout;
    std::map<std::string, std::string> settings;

    void set_shortcut(const std::string& table, const KeyChord& chord, const std::string& command_id);
    std::string to_json() const;
    static Workspace from_json(std::string_view json);
};

/// Applies and persists workspaces (<name>.json in folder) over captured default shortcut tables.
class WorkspaceManager {
public:
    explicit WorkspaceManager(ShortcutDispatcher& dispatcher, std::string folder = {});

    ShortcutDispatcher& dispatcher() { return *dispatcher_; }
    const std::string& folder() const { return folder_; }
    Workspace& current() { return current_; }
    const Workspace& current() const { return current_; }
    std::vector<ToolbarDefinition> default_toolbars;

    Event<> workspace_applied;

    void capture_defaults();
    void apply(Workspace workspace);
    void assign_shortcut(const std::string& table, const KeyChord& chord, const std::string& command_id);
    void remove_shortcut(const std::string& table, const KeyChord& chord);
    std::vector<std::string> available() const;
    void save(const Workspace* workspace = nullptr) const;
    Workspace load(const std::string& name) const;
    void reset_to_defaults();

private:
    static std::string sanitize(std::string_view name);

    ShortcutDispatcher* dispatcher_ = nullptr;
    std::string folder_;
    Workspace current_;
    std::map<std::string, ShortcutTable> defaults_;
};

} // namespace iui
