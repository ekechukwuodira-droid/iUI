// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <any>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "iui/core/base/event.hpp"
#include "iui/core/input/routing/input.hpp"
#include "iui/core/input/types/input_types.hpp"
#include "iui/core/property/property.hpp"

namespace iui {

class Window;

/// Basic command interface (used by Button, MenuItem, etc.).
class ICommand {
public:
    virtual ~ICommand() = default;
    virtual bool can_execute(const std::any& parameter = {}) const = 0;
    virtual void execute(const std::any& parameter = {}) = 0;
    Event<> can_execute_changed;
};

/// Delegate-backed ICommand implementation.
class RelayCommand final : public ICommand {
public:
    explicit RelayCommand(std::function<void(const std::any&)> execute,
                          std::function<bool(const std::any&)> can_execute = nullptr)
        : execute_(std::move(execute)), can_execute_(std::move(can_execute)) {}

    explicit RelayCommand(std::function<void()> execute, std::function<bool()> can_execute = nullptr)
        : execute_([fn = std::move(execute)](const std::any&) { if (fn) fn(); }),
          can_execute_(can_execute ? std::function<bool(const std::any&)>(
              [fn = std::move(can_execute)](const std::any&) { return fn(); }) : nullptr) {}

    bool can_execute(const std::any& parameter = {}) const override {
        return can_execute_ ? can_execute_(parameter) : true;
    }
    void execute(const std::any& parameter = {}) override {
        if (execute_ && can_execute(parameter)) execute_(parameter);
    }
    void raise_can_execute_changed() { can_execute_changed.emit(); }

private:
    std::function<void(const std::any&)> execute_;
    std::function<bool(const std::any&)> can_execute_;
};

/// Passed to UICommand handlers: parameter and invocation source ("code", "shortcut", "menu", "toolbar").
struct CommandContext {
    std::any parameter;
    std::string source = "code";
};

/// A named, user-visible action (menu item, toolbar button, shortcut target).
class UICommand {
public:
    UICommand(std::string id, std::string label,
              std::function<void(const CommandContext&)> execute,
              std::function<bool(const CommandContext&)> can_execute = nullptr,
              std::function<bool()> is_checked = nullptr);

    const std::string& id() const { return id_; }
    std::string label;
    std::string category = "General";
    std::string description;
    std::string icon;

    bool is_checkable() const { return static_cast<bool>(is_checked_); }
    bool is_checked() const { return is_checked_ ? is_checked_() : false; }
    bool can_execute(const CommandContext& ctx = {}) const { return can_execute_ ? can_execute_(ctx) : true; }
    void execute(const CommandContext& ctx = {}) { if (execute_) execute_(ctx); }

    Event<> state_changed;
    void raise_state_changed() { state_changed.emit(); }

private:
    std::string id_;
    std::function<void(const CommandContext&)> execute_;
    std::function<bool(const CommandContext&)> can_execute_;
    std::function<bool()> is_checked_;
};

struct CommandInvokedEventArgs {
    UICommand* command = nullptr;
    CommandContext context;
};

class CommandRegistry {
public:
    UICommand* register_command(std::unique_ptr<UICommand> command);
    UICommand* register_command(std::string id, std::string label, std::function<void()> execute,
                                std::string category = "General",
                                std::function<bool()> can_execute = nullptr,
                                std::function<bool()> is_checked = nullptr);
    UICommand* get(std::string_view id) const;
    bool contains(std::string_view id) const { return get(id) != nullptr; }
    std::vector<UICommand*> all() const;
    std::vector<std::string> categories() const;

    std::function<bool(const UICommand&)> gate;
    Event<const CommandInvokedEventArgs&> command_executing;
    Event<const CommandInvokedEventArgs&> command_invoked;

    bool execute(std::string_view id, const CommandContext& context = {});

private:
    static std::string norm(std::string_view s);
    std::map<std::string, std::unique_ptr<UICommand>> commands_;
};

/// One shortcut: a single gesture or a two-gesture chord ("Ctrl+K, Ctrl+C").
struct KeyChord {
    KeyGesture first{};
    std::optional<KeyGesture> second;

    KeyChord() = default;
    explicit KeyChord(KeyGesture f, std::optional<KeyGesture> s = std::nullopt) : first(f), second(s) {}

    bool is_chord() const { return second.has_value(); }
    bool operator==(const KeyChord& o) const = default;
    bool operator<(const KeyChord& o) const {
        if (!(first == o.first)) return first < o.first;
        if (second.has_value() != o.second.has_value()) return !second.has_value();
        return second.has_value() ? (*second < *o.second) : false;
    }

    std::string to_string() const;
    static bool try_parse(std::string_view text, KeyChord& out);
    static std::optional<KeyChord> parse(std::string_view text);
};

/// Shortcuts that apply in one context ("Main", "Text editing", "Curve editing", ...).
class ShortcutTable {
public:
    struct Conflict { KeyChord chord; std::string command_id; };

    explicit ShortcutTable(std::string name) : name_(std::move(name)) {}
    const std::string& name() const { return name_; }
    const std::map<KeyChord, std::string>& bindings() const { return bindings_; }

    void bind(const KeyChord& chord, std::string command_id) { bindings_[chord] = std::move(command_id); }
    bool bind(std::string_view chord_text, std::string command_id);
    bool unbind(const KeyChord& chord) { return bindings_.erase(chord) > 0; }
    void unbind_command(std::string_view command_id);
    std::optional<std::string> lookup(const KeyChord& chord) const;
    std::vector<KeyChord> gestures_for(std::string_view command_id) const;
    bool has_chord_prefix(const KeyGesture& first) const;
    std::vector<Conflict> conflicts(const KeyChord& chord) const;
    ShortcutTable clone(std::optional<std::string> new_name = std::nullopt) const;

private:
    std::string name_;
    std::map<KeyChord, std::string> bindings_;
};

/// Marker interface: visuals that accept typed text (plain-letter shortcuts yield to typing while focused).
class ITextInputTarget {
public:
    virtual ~ITextInputTarget() = default;
};

/// Marker interface: visuals that capture raw keys (shortcut editor key box).
class IKeyCaptureTarget {
public:
    virtual ~IKeyCaptureTarget() = default;
};

/// Turns key presses into commands across active context shortcut tables down to "Main".
class ShortcutDispatcher {
public:
    static constexpr const char* kMainTable = "Main";

    explicit ShortcutDispatcher(CommandRegistry& registry);

    CommandRegistry& registry() { return *registry_; }
    int chord_timeout_ms = 2000;
    const std::map<std::string, ShortcutTable>& tables() const { return tables_; }
    ShortcutTable& main();
    ShortcutTable& table(std::string_view name);
    void replace_table(ShortcutTable t);
    void push_context(std::string_view table_name);
    void pop_context(std::string_view table_name);
    const std::vector<std::string>& active_contexts() const { return active_contexts_; }
    std::optional<KeyGesture> pending_chord() const { return pending_first_; }
    Event<> pending_chord_changed;

    std::optional<std::string> gesture_text(std::string_view command_id) const;
    std::optional<std::string> resolve(const KeyChord& chord) const;
    bool process_key(const KeyGesture& gesture, bool text_input_focused = false, std::optional<std::int64_t> timestamp_ms = std::nullopt);
    void attach(Window& window);

private:
    std::vector<const ShortcutTable*> search_order() const;
    void set_pending(std::optional<KeyGesture> g, std::int64_t at);
    static bool is_plain_typing_key(const KeyGesture& g);
    static std::string norm(std::string_view s);

    CommandRegistry* registry_ = nullptr;
    std::map<std::string, ShortcutTable> tables_;
    std::vector<std::string> active_contexts_;
    std::optional<KeyGesture> pending_first_;
    std::int64_t pending_since_ = 0;
};

} // namespace iui
