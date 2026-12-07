// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/input/navigation/navigation.hpp"
#include <algorithm>
#include <cctype>
#include "iui/core/window/window.hpp"

namespace iui {

namespace {
void flatten_tree(Visual& v, std::vector<Visual*>& out) {
    out.push_back(&v);
    std::vector<Visual*> kids;
    kids.reserve(v.children().size());
    for (const auto& c : v.children()) kids.push_back(c.get());
    std::stable_sort(kids.begin(), kids.end(), [](Visual* a, Visual* b) { return a->z_index() < b->z_index(); });
    for (Visual* c : kids) flatten_tree(*c, out);
}

std::vector<Visual*> collect_focusables(Visual& root) {
    std::vector<Visual*> all;
    flatten_tree(root, all);
    std::vector<Visual*> items;
    for (Visual* v : all) {
        if (v->visibility() == Visibility::Visible && v->enabled() && v->focusable() && v->is_tab_stop() && v->is_hit_test_visible()) {
            items.push_back(v);
        }
    }
    std::stable_sort(items.begin(), items.end(), [](Visual* a, Visual* b) { return a->tab_index() < b->tab_index(); });
    return items;
}

std::unordered_map<char, Control*>& access_keys() {
    static std::unordered_map<char, Control*> m;
    return m;
}
} // namespace

bool KeyboardNavigation::focus(Visual& root, Visual* target) {
    if (!target) return false;
    if (auto* w = dynamic_cast<Window*>(root.root())) {
        w->input().focus.set_focus(target);
        return w->input().focus.focused() == target;
    }
    return target->focusable();
}

bool KeyboardNavigation::move_focus(Visual& root, Visual* current, bool forward) {
    Visual* next = FocusNavigation::find_next(root, current, forward);
    return next && focus(root, next);
}

Visual* FocusNavigation::find_next(Visual& root, Visual* current, bool forward) {
    auto items = collect_focusables(root);
    if (items.empty()) return nullptr;
    int idx = -1;
    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
        if (items[static_cast<std::size_t>(i)] == current) { idx = i; break; }
    }
    int n = static_cast<int>(items.size());
    if (idx < 0) idx = forward ? -1 : 0;
    int next = (idx + (forward ? 1 : -1) + n) % n;
    return items[static_cast<std::size_t>(next)];
}

bool FocusNavigation::move(FocusManager& manager, Visual& root, Visual* current, bool forward) {
    Visual* target = find_next(root, current, forward);
    if (!target) return false;
    manager.set_focus(target);
    return manager.focused() == target;
}

void AccessKeyManager::register_key(char key, Control* target) {
    char k = static_cast<char>(std::toupper(static_cast<unsigned char>(key)));
    if (target) access_keys()[k] = target;
    else access_keys().erase(k);
}

void AccessKeyManager::unregister_target(Control* target) {
    auto& m = access_keys();
    for (auto it = m.begin(); it != m.end();) {
        if (it->second == target) it = m.erase(it);
        else ++it;
    }
}

bool AccessKeyManager::invoke(char key) {
    char k = static_cast<char>(std::toupper(static_cast<unsigned char>(key)));
    auto& m = access_keys();
    auto it = m.find(k);
    if (it == m.end() || !it->second || !it->second->enabled() || !it->second->visible()) return false;
    it->second->invoke_access_key();
    return true;
}

void AccessKeyManager::clear() { access_keys().clear(); }

Visual* PointerManager::hit_test(Visual& root, Point position) {
    mouse.position = position;
    mouse.over = root.hit_test(position);
    return mouse.over;
}

bool PointerManager::press(Visual& root, PointerEventArgs& args) {
    Visual* target = capture.captured() ? capture.captured() : hit_test(root, args.position);
    if (!target) return false;
    target->pointer_pressed.emit(args);
    return args.handled;
}

} // namespace iui
