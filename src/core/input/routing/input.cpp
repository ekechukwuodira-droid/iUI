// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/input/routing/input.hpp"
#include "iui/core/controls/overlays/overlays.hpp"
#include <algorithm>
#include <cmath>
#include <mutex>

namespace iui {

// ----------------------------------------------------------------------------- live managers (for ~Visual)
namespace {
std::mutex g_mutex;
std::vector<InputManager*>& managers() { static std::vector<InputManager*> v; return v; }

std::vector<Visual*> path_to(Visual* target) {
    std::vector<Visual*> p;
    for (Visual* v = target; v; v = v->parent()) p.push_back(v);
    std::reverse(p.begin(), p.end());
    return p;
}

/// Tunnel (preview) root -> target, then bubble target -> root, until handled.
template <class Args>
void route(Visual* target, Args& e, Event<Args&> Visual::*preview, Event<Args&> Visual::*bubble) {
    if (!target) return;
    const auto path = path_to(target);
    if (preview) for (Visual* v : path) { (v->*preview).emit(e); if (e.handled) return; }
    if (bubble) for (auto it = path.rbegin(); it != path.rend(); ++it) { ((*it)->*bubble).emit(e); if (e.handled) return; }
}

Visual* nearest_focusable(Visual* v) { for (; v; v = v->parent()) if (v->focusable() && v->enabled()) return v; return nullptr; }
Visual* nearest_control(Visual* v) { for (Visual* c = v; c; c = c->parent()) if (dynamic_cast<Control*>(c)) return c; return v; }
} // namespace

InputManager::InputManager() { std::lock_guard<std::mutex> l(g_mutex); managers().push_back(this); }
InputManager::~InputManager() {
    std::lock_guard<std::mutex> l(g_mutex);
    managers().erase(std::remove(managers().begin(), managers().end(), this), managers().end());
}
void InputManager::visual_destroyed(Visual* v) {
    std::vector<InputManager*> copy;
    { std::lock_guard<std::mutex> l(g_mutex); copy = managers(); }
    for (auto* m : copy) m->forget(v);
}
void InputManager::forget(Visual* v) {
    if (hover_ == v) hover_ = nullptr;
    if (mouse_capture.captured_ == v) mouse_capture.captured_ = nullptr;
    if (focus.focused_ == v) focus.focused_ = nullptr;
}

// ----------------------------------------------------------------------------- capture and focus
void MouseCapture::capture(Visual* v) {
    if (captured_ == v) return;
    Visual* old = captured_;
    captured_ = v;
    if (old) old->pointer_capture_lost.emit();
    changed.emit(v);
}
void MouseCapture::release() {
    if (!captured_) return;
    Visual* old = captured_;
    captured_ = nullptr;
    old->pointer_capture_lost.emit();
    changed.emit(nullptr);
}
void FocusManager::set_focus(Visual* v) {
    if (focused_ == v) return;
    Visual* old = focused_;
    focused_ = v;
    if (old) { old->focused_ = false; old->lost_focus.emit(); }
    if (v) { v->focused_ = true; v->got_focus.emit(); }
}

// ----------------------------------------------------------------------------- pointer
namespace {
/// The root's overlay layer (popups, dropdown lists, tooltips), if it has one.
OverlayLayer* overlay_of(Visual& root) {
    for (const auto& c : root.children())
        if (auto* l = dynamic_cast<OverlayLayer*>(c.get())) return l;
    return nullptr;
}
/// What is under a point: popups first (they float over everything), then the visual tree.
Visual* hit_with_overlays(Visual& root, Point p) {
    if (auto* l = overlay_of(root))
        if (Visual* h = l->hit_test_overlays(p)) return h;
    return root.hit_test(p);
}
} // namespace

Visual* InputManager::target_for(Visual& root, Point p) {
    if (mouse_capture.captured()) return mouse_capture.captured();
    Visual* hit = hit_with_overlays(root, p);
    return hit ? hit : &root;
}

void InputManager::update_hover(Visual* target) {
    if (hover_ == target) return;
    const auto old_path = path_to(hover_), new_path = path_to(target);
    Visual* const old_hover = hover_;
    hover_ = target;
    (void)old_hover;
    auto contains = [](const std::vector<Visual*>& p, Visual* v) { return std::find(p.begin(), p.end(), v) != p.end(); };
    for (auto it = old_path.rbegin(); it != old_path.rend(); ++it)
        if (!contains(new_path, *it)) { (*it)->pointer_over_ = false; (*it)->pointer_exited.emit(); }
    for (Visual* v : new_path)
        if (!contains(old_path, v)) { v->pointer_over_ = true; v->pointer_entered.emit(); }
}

void InputManager::process_pointer_moved(Visual& root, PointerEventArgs& e) {
    last_position_ = e.position;
    Visual* target = target_for(root, e.position);
    update_hover(target);
    route(target, e, &Visual::preview_pointer_moved, &Visual::pointer_moved);
}

void InputManager::process_pointer_pressed(Visual& root, PointerEventArgs& e) {
    last_position_ = e.position;
    // A press outside an open dropdown or popup closes it (unless it is on the popup or its own box).
    if (!mouse_capture.captured())
        if (auto* l = overlay_of(root)) l->dismiss_for_press(e.position);
    Visual* target = target_for(root, e.position);
    update_hover(target);
    const bool same = e.button == last_click_button_
        && e.timestamp_ms - last_click_time_ <= double_click_time_ms
        && std::fabs(e.position.x - last_click_position_.x) <= double_click_distance
        && std::fabs(e.position.y - last_click_position_.y) <= double_click_distance;
    click_count_ = same ? click_count_ + 1 : 1;
    last_click_time_ = e.timestamp_ms; last_click_position_ = e.position; last_click_button_ = e.button;
    e.click_count = click_count_;
    if (Visual* f = nearest_focusable(target)) focus.set_focus(f);
    if (!mouse_capture.captured()) mouse_capture.capture(nearest_control(target));
    route(target, e, &Visual::preview_pointer_pressed, &Visual::pointer_pressed);
}

void InputManager::process_pointer_released(Visual& root, PointerEventArgs& e) {
    last_position_ = e.position;
    Visual* target = target_for(root, e.position);
    route(target, e, &Visual::preview_pointer_released, &Visual::pointer_released);
    // Capture lasts until the last button comes up: releasing one button of two (a right-click during a left drag)
    // must not end the drag the other button is still making.
    static constexpr PointerButtons kFlag[] = {PointerButtons::None, PointerButtons::Left, PointerButtons::Right,
                                               PointerButtons::Middle, PointerButtons::X1, PointerButtons::X2};
    const unsigned released = static_cast<unsigned>(kFlag[static_cast<int>(e.button)]);
    const bool others_held = (static_cast<unsigned>(e.buttons) & ~released) != 0;
    if (!others_held || e.kind != PointerKind::Mouse) mouse_capture.release();
    update_hover(hit_with_overlays(root, e.position));
}

void InputManager::process_pointer_wheel(Visual& root, PointerEventArgs& e) {
    last_position_ = e.position;
    route(target_for(root, e.position), e, static_cast<Event<PointerEventArgs&> Visual::*>(nullptr), &Visual::pointer_wheel);
}

void InputManager::process_pointer_leave() { if (!mouse_capture.captured()) update_hover(nullptr); }

std::shared_ptr<Cursor> InputManager::resolve_custom_cursor(Visual& root, Point p) {
    for (Visual* v = target_for(root, p); v; v = v->parent()) {
        if (v->custom_cursor()) return v->custom_cursor();
        if (v->cursor()) return nullptr;
    }
    return nullptr;
}

StandardCursor InputManager::resolve_cursor(Visual& root, Point p) {
    for (Visual* v = target_for(root, p); v; v = v->parent())
        if (v->cursor()) return *v->cursor();
    return StandardCursor::Arrow;
}

// ----------------------------------------------------------------------------- keyboard and text
bool InputManager::process_key(Visual& root, KeyEventArgs& e) {
    Visual* target = focus.focused() ? focus.focused() : &root;
    route(target, e, &Visual::preview_key_down, &Visual::key_down);
    return e.handled;
}
bool InputManager::process_key_up(Visual& root, KeyEventArgs& e) {
    Visual* target = focus.focused() ? focus.focused() : &root;
    route(target, e, static_cast<Event<KeyEventArgs&> Visual::*>(nullptr), &Visual::key_up);
    return e.handled;
}
void InputManager::process_text(Visual& root, TextInputEventArgs& e) {
    Visual* target = focus.focused() ? focus.focused() : &root;
    route(target, e, static_cast<Event<TextInputEventArgs&> Visual::*>(nullptr), &Visual::text_input);
}

// ----------------------------------------------------------------------------- TextInputAssembler
std::string TextInputAssembler::to_utf8(char32_t cp) {
    std::string s;
    if (cp < 0x80) s += static_cast<char>(cp);
    else if (cp < 0x800) { s += static_cast<char>(0xC0 | (cp >> 6)); s += static_cast<char>(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) { s += static_cast<char>(0xE0 | (cp >> 12)); s += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); s += static_cast<char>(0x80 | (cp & 0x3F)); }
    else { s += static_cast<char>(0xF0 | (cp >> 18)); s += static_cast<char>(0x80 | ((cp >> 12) & 0x3F)); s += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); s += static_cast<char>(0x80 | (cp & 0x3F)); }
    return s;
}
std::optional<std::string> TextInputAssembler::feed(char16_t c) {
    if (c >= 0xD800 && c <= 0xDBFF) { pending_high_ = c; return std::nullopt; }
    if (c >= 0xDC00 && c <= 0xDFFF) {
        if (pending_high_) {
            const char32_t cp = 0x10000 + ((static_cast<char32_t>(pending_high_) - 0xD800) << 10) + (static_cast<char32_t>(c) - 0xDC00);
            pending_high_ = 0;
            return to_utf8(cp);
        }
        return std::nullopt; // orphan low surrogate
    }
    pending_high_ = 0;
    return is_text_character(c) ? std::optional<std::string>(to_utf8(c)) : std::nullopt;
}

} // namespace iui
