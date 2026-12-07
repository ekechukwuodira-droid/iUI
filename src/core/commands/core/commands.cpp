// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/commands/core/commands.hpp"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <set>
#include <stdexcept>
#include "iui/core/window/window.hpp"

namespace iui {

namespace {
std::string to_lower_ascii(std::string_view sv) {
    std::string out(sv.size(), '\0');
    for (std::size_t i = 0; i < sv.size(); ++i)
        out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(sv[i])));
    return out;
}

std::int64_t now_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

std::string_view trim_sv(std::string_view sv) {
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.front()))) sv.remove_prefix(1);
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.back()))) sv.remove_suffix(1);
    return sv;
}
} // namespace

UICommand::UICommand(std::string id, std::string lbl,
                     std::function<void(const CommandContext&)> execute,
                     std::function<bool(const CommandContext&)> can_execute,
                     std::function<bool()> is_checked)
    : label(lbl.empty() ? id : std::move(lbl)), id_(std::move(id)),
      execute_(std::move(execute)), can_execute_(std::move(can_execute)), is_checked_(std::move(is_checked)) {
    if (id_.empty()) throw std::invalid_argument("Command id is required.");
    if (!execute_) throw std::invalid_argument("Command execute callback is required.");
}

std::string CommandRegistry::norm(std::string_view s) { return to_lower_ascii(s); }

UICommand* CommandRegistry::register_command(std::unique_ptr<UICommand> command) {
    if (!command) throw std::invalid_argument("Command is null.");
    std::string key = norm(command->id());
    UICommand* raw = command.get();
    commands_[key] = std::move(command);
    return raw;
}

UICommand* CommandRegistry::register_command(std::string id, std::string label, std::function<void()> execute,
                                             std::string category, std::function<bool()> can_execute,
                                             std::function<bool()> is_checked) {
    auto cmd = std::make_unique<UICommand>(
        std::move(id), std::move(label),
        [fn = std::move(execute)](const CommandContext&) { if (fn) fn(); },
        can_execute ? std::function<bool(const CommandContext&)>(
                          [fn = std::move(can_execute)](const CommandContext&) { return fn(); })
                    : nullptr,
        std::move(is_checked));
    cmd->category = std::move(category);
    return register_command(std::move(cmd));
}

UICommand* CommandRegistry::get(std::string_view id) const {
    auto it = commands_.find(norm(id));
    return it != commands_.end() ? it->second.get() : nullptr;
}

std::vector<UICommand*> CommandRegistry::all() const {
    std::vector<UICommand*> out;
    out.reserve(commands_.size());
    for (const auto& [k, v] : commands_) out.push_back(v.get());
    return out;
}

std::vector<std::string> CommandRegistry::categories() const {
    std::map<std::string, std::string> unique;
    for (const auto& [k, v] : commands_) {
        std::string lk = norm(v->category);
        if (!unique.count(lk)) unique[lk] = v->category;
    }
    std::vector<std::string> out;
    out.reserve(unique.size());
    for (const auto& [k, v] : unique) out.push_back(v);
    return out;
}

bool CommandRegistry::execute(std::string_view id, const CommandContext& context) {
    UICommand* c = get(id);
    if (!c || !c->can_execute(context)) return false;
    if (gate && !gate(*c)) return false;
    CommandInvokedEventArgs args{c, context};
    command_executing.emit(args);
    c->execute(context);
    command_invoked.emit(args);
    return true;
}

std::string KeyChord::to_string() const {
    return second ? (first.to_string() + ", " + second->to_string()) : first.to_string();
}

bool KeyChord::try_parse(std::string_view text, KeyChord& out) {
    out = {};
    text = trim_sv(text);
    if (text.empty()) return false;
    // Try whole string first (handles "Ctrl+," where ',' is the key itself).
    KeyGesture single;
    if (KeyGesture::try_parse(text, single)) {
        out = KeyChord(single);
        return true;
    }
    auto comma = text.find(',');
    if (comma == std::string_view::npos) return false;
    std::string_view p1 = trim_sv(text.substr(0, comma));
    std::string_view p2 = trim_sv(text.substr(comma + 1));
    if (p1.empty() || p2.empty()) return false;
    KeyGesture g1, g2;
    if (!KeyGesture::try_parse(p1, g1) || !KeyGesture::try_parse(p2, g2)) return false;
    out = KeyChord(g1, g2);
    return true;
}

std::optional<KeyChord> KeyChord::parse(std::string_view text) {
    KeyChord c;
    return try_parse(text, c) ? std::optional<KeyChord>(c) : std::nullopt;
}

bool ShortcutTable::bind(std::string_view chord_text, std::string command_id) {
    KeyChord c;
    if (!KeyChord::try_parse(chord_text, c)) return false;
    bind(c, std::move(command_id));
    return true;
}

void ShortcutTable::unbind_command(std::string_view command_id) {
    std::string key = to_lower_ascii(command_id);
    for (auto it = bindings_.begin(); it != bindings_.end();) {
        if (to_lower_ascii(it->second) == key) it = bindings_.erase(it);
        else ++it;
    }
}

std::optional<std::string> ShortcutTable::lookup(const KeyChord& chord) const {
    auto it = bindings_.find(chord);
    return it != bindings_.end() ? std::optional<std::string>(it->second) : std::nullopt;
}

std::vector<KeyChord> ShortcutTable::gestures_for(std::string_view command_id) const {
    std::vector<KeyChord> out;
    std::string key = to_lower_ascii(command_id);
    for (const auto& [k, v] : bindings_) {
        if (to_lower_ascii(v) == key) out.push_back(k);
    }
    return out;
}

bool ShortcutTable::has_chord_prefix(const KeyGesture& first) const {
    for (const auto& [k, v] : bindings_) {
        if (k.is_chord() && k.first == first) return true;
    }
    return false;
}

std::vector<ShortcutTable::Conflict> ShortcutTable::conflicts(const KeyChord& chord) const {
    std::vector<Conflict> list;
    for (const auto& [k, id] : bindings_) {
        if (k == chord ||
            (chord.is_chord() && !k.is_chord() && k.first == chord.first) ||
            (!chord.is_chord() && k.is_chord() && k.first == chord.first)) {
            list.push_back({k, id});
        }
    }
    return list;
}

ShortcutTable ShortcutTable::clone(std::optional<std::string> new_name) const {
    ShortcutTable copy(new_name.value_or(name_));
    copy.bindings_ = bindings_;
    return copy;
}

ShortcutDispatcher::ShortcutDispatcher(CommandRegistry& registry) : registry_(&registry) {
    tables_.emplace(norm(kMainTable), ShortcutTable(kMainTable));
}

std::string ShortcutDispatcher::norm(std::string_view s) { return to_lower_ascii(s); }

ShortcutTable& ShortcutDispatcher::main() { return tables_.at(norm(kMainTable)); }

ShortcutTable& ShortcutDispatcher::table(std::string_view name) {
    std::string key = norm(name);
    auto it = tables_.find(key);
    if (it != tables_.end()) return it->second;
    return tables_.emplace(key, ShortcutTable(std::string(name))).first->second;
}

void ShortcutDispatcher::replace_table(ShortcutTable t) {
    std::string key = norm(t.name());
    tables_.insert_or_assign(key, std::move(t));
}

void ShortcutDispatcher::push_context(std::string_view table_name) {
    (void)table(table_name);
    pop_context(table_name);
    active_contexts_.emplace_back(table_name);
}

void ShortcutDispatcher::pop_context(std::string_view table_name) {
    std::string key = norm(table_name);
    active_contexts_.erase(std::remove_if(active_contexts_.begin(), active_contexts_.end(),
                                          [&](const std::string& s) { return norm(s) == key; }),
                           active_contexts_.end());
}

std::vector<const ShortcutTable*> ShortcutDispatcher::search_order() const {
    std::vector<const ShortcutTable*> order;
    for (auto it = active_contexts_.rbegin(); it != active_contexts_.rend(); ++it) {
        auto found = tables_.find(norm(*it));
        if (found != tables_.end()) order.push_back(&found->second);
    }
    auto main_it = tables_.find(norm(kMainTable));
    if (main_it != tables_.end()) order.push_back(&main_it->second);
    return order;
}

std::optional<std::string> ShortcutDispatcher::gesture_text(std::string_view command_id) const {
    for (const auto* t : search_order()) {
        auto gs = t->gestures_for(command_id);
        if (!gs.empty()) return gs.front().to_string();
    }
    return std::nullopt;
}

std::optional<std::string> ShortcutDispatcher::resolve(const KeyChord& chord) const {
    for (const auto* t : search_order()) {
        if (auto id = t->lookup(chord)) return id;
    }
    return std::nullopt;
}

bool ShortcutDispatcher::is_plain_typing_key(const KeyGesture& g) {
    bool has_cmd_mod = has_flag(g.modifiers, ModifierKeys::Control) ||
                       has_flag(g.modifiers, ModifierKeys::Alt) ||
                       has_flag(g.modifiers, ModifierKeys::Windows);
    if (has_cmd_mod) return false;
    int k = static_cast<int>(g.key);
    bool is_fn = (k >= static_cast<int>(Keys::F1) && k <= static_cast<int>(Keys::F24));
    return !is_fn && g.key != Keys::Escape && g.key != Keys::Delete && g.key != Keys::Insert;
}

bool ShortcutDispatcher::process_key(const KeyGesture& gesture, bool text_input_focused,
                                     std::optional<std::int64_t> timestamp_ms) {
    std::int64_t now = timestamp_ms.value_or(now_ms());
    switch (gesture.key) {
        case Keys::Shift: case Keys::Control: case Keys::Alt:
        case Keys::LeftShift: case Keys::RightShift:
        case Keys::LeftControl: case Keys::RightControl:
        case Keys::LeftAlt: case Keys::RightAlt:
        case Keys::LeftWindows: case Keys::RightWindows:
            return false;
        default: break;
    }
    if (pending_first_.has_value()) {
        KeyGesture first = *pending_first_;
        std::int64_t since = pending_since_;
        set_pending(std::nullopt, 0);
        if (now - since <= chord_timeout_ms) {
            if (auto id = resolve(KeyChord(first, gesture))) {
                registry_->execute(*id, CommandContext{{}, "shortcut"});
                return true;
            }
            return true;
        }
    }
    if (text_input_focused && is_plain_typing_key(gesture)) return false;
    for (const auto* t : search_order()) {
        if (t->has_chord_prefix(gesture)) {
            set_pending(gesture, now);
            return true;
        }
    }
    auto single = resolve(KeyChord(gesture));
    if (!single) return false;
    return registry_->execute(*single, CommandContext{{}, "shortcut"});
}

void ShortcutDispatcher::set_pending(std::optional<KeyGesture> g, std::int64_t at) {
    pending_first_ = g;
    pending_since_ = at;
    pending_chord_changed.emit();
}

void ShortcutDispatcher::attach(Window& window) {
    window.preview_key_down.connect([this, &window](KeyEventArgs& e) {
        if (e.handled) return;
        Visual* focused = window.input().focus.focused();
        for (Visual* p = focused; p; p = p->parent()) {
            if (dynamic_cast<IKeyCaptureTarget*>(p)) return;
        }
        bool typing = false;
        for (Visual* p = focused; p; p = p->parent()) {
            if (dynamic_cast<ITextInputTarget*>(p)) { typing = true; break; }
        }
        if (process_key(e.gesture(), typing)) e.handled = true;
    });
}

} // namespace iui
