// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/controls/overlays/overlays.hpp"
#include <algorithm>
#include <cmath>
#include <sstream>
#include "iui/core/layout/text_layout/text_layout.hpp"

namespace iui {

// ----------------------------------------------------------------------------- OverlayLayer

OverlayLayer::OverlayLayer() {
    set_z_index(std::numeric_limits<int>::max());
    set_hit_test_self(false);
}

void OverlayLayer::show(Visual* visual, Point placement, int z_index) {
    if (!visual || visual == this || visual->is_ancestor_of(this)) return;
    for (auto& e : entries_) {
        if (e.visual == visual) {
            e.placement = placement;
            e.z_index = z_index;
            visual->set_z_index(z_index);
            invalidate_arrange();
            invalidate_render();
            return;
        }
    }
    visual->set_z_index(z_index);
    entries_.push_back({visual, placement, z_index});
    invalidate_arrange();
    invalidate_render();
}

void OverlayLayer::hide(Visual* visual) {
    auto it = std::remove_if(entries_.begin(), entries_.end(), [visual](const Entry& e) { return e.visual == visual; });
    if (it != entries_.end()) {
        entries_.erase(it, entries_.end());
        invalidate_arrange();
        invalidate_render();
    }
}

void OverlayLayer::move(Visual* visual, Point placement) {
    for (auto& e : entries_) {
        if (e.visual == visual) {
            e.placement = placement;
            invalidate_arrange();
            invalidate_render();
            return;
        }
    }
}

Point OverlayLayer::placement_of(const Visual* visual) const {
    for (const auto& e : entries_) {
        if (e.visual == visual) return e.placement;
    }
    return {};
}

bool OverlayLayer::contains(const Visual* visual) const {
    for (const auto& e : entries_) if (e.visual == visual) return true;
    return false;
}

void OverlayLayer::arrange_core(const Rect& r) {
    auto sorted = entries_;
    std::stable_sort(sorted.begin(), sorted.end(), [](const Entry& a, const Entry& b) { return a.z_index < b.z_index; });
    for (const auto& e : sorted) {
        if (!e.visual) continue;
        e.visual->measure({r.width, r.height});
        Size d = e.visual->desired_size();
        e.visual->arrange({r.x + e.placement.x, r.y + e.placement.y, d.width, d.height});
    }
}

Visual* OverlayLayer::hit_test_overlays(Point p) {
    if (!visible() || !is_hit_test_visible() || !enabled()) return nullptr;
    auto sorted = entries_;
    std::stable_sort(sorted.begin(), sorted.end(), [](const Entry& a, const Entry& b) { return a.z_index < b.z_index; });
    for (auto it = sorted.rbegin(); it != sorted.rend(); ++it) {
        if (it->visual) {
            if (Visual* hit = it->visual->hit_test(p)) return hit;
        }
    }
    return nullptr;
}

void OverlayLayer::dismiss_for_press(Point p) {
    std::vector<Popup*> closing;
    for (const auto& e : entries_) {
        auto* pop = dynamic_cast<Popup*>(e.visual);
        if (!pop || !pop->is_open()) continue;
        if (pop->dismiss_mode == OverlayDismissMode::AnyPointerDown) { closing.push_back(pop); continue; }
        if (pop->dismiss_mode != OverlayDismissMode::OutsidePointerDown) continue;
        if (pop->hit_test(p)) continue;
        if (pop->placement_target && pop->placement_target->bounds().contains(p)) continue;
        if (pop->owner && pop->owner->bounds().contains(p)) continue;
        closing.push_back(pop);
    }
    for (auto* pop : closing) pop->hide();
}

void OverlayLayer::render(DrawingContext& dc) {
    auto sorted = entries_;
    std::stable_sort(sorted.begin(), sorted.end(), [](const Entry& a, const Entry& b) { return a.z_index < b.z_index; });
    for (const auto& e : sorted) {
        if (e.visual && e.visual->visible()) {
            e.visual->render(dc);
        }
    }
}

// ----------------------------------------------------------------------------- OverlayManager

OverlayLayer* OverlayManager::get_or_create(Visual& root) {
    for (const auto& c : root.children()) {
        if (auto* layer = dynamic_cast<OverlayLayer*>(c.get())) return layer;
    }
    return root.add_child(std::make_unique<OverlayLayer>());
}

Visual* OverlayManager::find_root(Visual* v) {
    if (!v) return nullptr;
    while (v->parent()) v = v->parent();
    return v;
}

// ----------------------------------------------------------------------------- Popup

Point Popup::resolve_placement() const {
    if (!placement_target) return placement;
    Rect b = placement_target->bounds();
    switch (placement_mode) {
        case PlacementMode::Top: return {b.x, b.y - bounds().height};
        case PlacementMode::Left: return {b.x - bounds().width, b.y};
        case PlacementMode::Right: return {b.right(), b.y};
        case PlacementMode::Center: return {b.x + (b.width - bounds().width) * 0.5f, b.y + (b.height - bounds().height) * 0.5f};
        default: return {b.x, b.bottom()};
    }
}

void Popup::show() {
    if (open_) return;
    Visual* anchor = owner ? owner : (placement_target ? placement_target : parent());
    Visual* root = OverlayManager::find_root(anchor);
    if (root && root != this && !is_ancestor_of(root)) {
        active_layer_ = OverlayManager::get_or_create(*root);
        active_layer_->show(this, resolve_placement());
    }
    open_ = true;
    opened.emit();
    invalidate_render();
}

void Popup::hide() {
    if (!open_) return;
    if (active_layer_) {
        active_layer_->hide(this);
        active_layer_ = nullptr;
    }
    open_ = false;
    closed.emit();
    invalidate_render();
}

void Popup::render(DrawingContext& dc) {
    if (!open_) return;
    if (background() >> 24) dc.fill_rect(bounds(), background(), 1.f, corner_radius());
    if (border_brush() >> 24) dc.stroke_rect(bounds(), border_brush(), std::max(1.f, border_thickness()), corner_radius());
    if (content()) content()->render(dc);
}

// ----------------------------------------------------------------------------- WindowLike

void WindowLike::show() {
    if (open_) return;
    Visual* anchor = owner ? owner : parent();
    Visual* root = OverlayManager::find_root(anchor);
    if (root && root != this && !is_ancestor_of(root)) {
        active_layer_ = OverlayManager::get_or_create(*root);
        active_layer_->show(this, {0.f, 0.f}, std::numeric_limits<int>::max() - 1);
    }
    open_ = true;
    invalidate_render();
}

void WindowLike::close() {
    if (!open_) return;
    if (active_layer_) {
        active_layer_->hide(this);
        active_layer_ = nullptr;
    }
    open_ = false;
    closed.emit();
    invalidate_render();
}

// ----------------------------------------------------------------------------- ToolTipService & ToolTip

const TypedProperty<std::string>& ToolTipService::tip_property() {
    static const auto p = TypedProperty<std::string>::register_attached("ToolTip", "ToolTipService", std::string{});
    return p;
}
void ToolTipService::set_tooltip(Visual& v, std::string value) { v.set_value(tip_property(), std::move(value)); }
std::string ToolTipService::get_tooltip(const Visual& v) { return v.get_value(tip_property()); }

void ToolTip::render(DrawingContext& dc) {
    if (!is_open()) return;
    dc.box(bounds(), 0xFFFFFFFFu, 0xFF888888u, 3.f);
    if (!tip.empty()) dc.text_in_box(bounds(), tip, 0xFF202124u, 12.f, 6.f);
}

// ----------------------------------------------------------------------------- ToolTipPresenter

ToolTipPresenter::ToolTipPresenter(std::function<OverlayLayer*()> layer_provider)
    : layer_provider_(std::move(layer_provider)) {
    set_is_hit_test_visible(false);
    set_focusable(false);
}

std::optional<std::string> ToolTipPresenter::text() const {
    if (!shown_) return std::nullopt;
    std::string joined;
    for (std::size_t i = 0; i < lines_.size(); ++i) {
        if (i > 0) joined.push_back('\n');
        joined += lines_[i];
    }
    return joined;
}

std::optional<std::string> ToolTipPresenter::resolve(Visual* hit, Point position) {
    for (Visual* v = hit; v; v = v->parent()) {
        if (dynamic_cast<ToolTipPresenter*>(v)) return std::nullopt;
        if (auto* provider = dynamic_cast<IToolTipProvider*>(v)) {
            if (auto t = provider->tooltip_at(position); t && !t->empty()) return t;
        }
        std::string tip = ToolTipService::get_tooltip(*v);
        if (!tip.empty()) return tip;
    }
    return std::nullopt;
}

void ToolTipPresenter::on_pointer_activity_dismiss(bool left_window) {
    if (pending_.has_value()) suppressed_ = pending_;
    if (left_window) suppressed_.reset();
    hide();
}

void ToolTipPresenter::on_pointer_moved(Visual* hit, Point position, PointerButtons buttons) {
    pointer_ = position;
    if (!is_active || buttons != PointerButtons::None) { hide(); return; }
    auto t = resolve(hit, position);
    if (t != suppressed_) suppressed_.reset();
    if (!t || t == suppressed_) { pending_.reset(); hide(); return; }
    if (t == pending_) {
        if (shown_ && active_layer_) active_layer_->move(this, place_for(*active_layer_));
        else if (initial_delay_ms <= 0) show_now();
        return;
    }
    bool was_showing = shown_;
    hide_impl(true);
    pending_ = t;
    int delay = was_showing ? reshow_delay_ms : initial_delay_ms;
    if (delay <= 0) { show_now(); return; }
    std::string expected = *t;
    timer_.start(delay, [this, expected] { if (pending_ && *pending_ == expected) show_now(); });
}

void ToolTipPresenter::show_now() {
    if (!pending_) return;
    OverlayLayer* layer = layer_provider_ ? layer_provider_() : nullptr;
    if (!layer) return;
    lines_ = wrap_text(*pending_);
    TextLayoutOptions opts{"Segoe UI", kFontSize, FontWeight::Normal, FontStyle::Normal, TextAlignment::Left, kNaN, false};
    float w = 0.f;
    for (const auto& l : lines_) w = std::max(w, TextLayoutEngine::measure_width(l.empty() ? " " : l, opts));
    float line_h = std::ceil(kFontSize * 1.38f);
    set_width(std::ceil(w + 2.f * kPadding + 2.f));
    set_height(std::ceil(static_cast<float>(lines_.size()) * line_h + 2.f * kPadding - 2.f));
    shown_ = true;
    active_layer_ = layer;
    layer->show(this, place_for(*layer), std::numeric_limits<int>::max());
    invalidate_measure();
    invalidate_render();
    if (auto_hide_delay_ms > 0) {
        std::string expected = *pending_;
        timer_.start(auto_hide_delay_ms, [this, expected] {
            if (pending_ && *pending_ == expected) { suppressed_ = expected; hide(); }
        });
    }
}

void ToolTipPresenter::hide() { hide_impl(false); }

void ToolTipPresenter::hide_impl(bool keep_timer_state) {
    if (!keep_timer_state) { timer_.stop(); pending_.reset(); }
    if (!shown_) return;
    shown_ = false;
    if (active_layer_) { active_layer_->hide(this); active_layer_ = nullptr; }
}

Point ToolTipPresenter::place_for(OverlayLayer& layer) const {
    Rect area = layer.bounds();
    float x = pointer_.x + 2.f, y = pointer_.y + 22.f;
    if (area.width > 0.f && x + width() > area.right() - 2.f) x = std::max(area.x + 2.f, area.right() - 2.f - width());
    if (area.height > 0.f && y + height() > area.bottom() - 2.f) y = std::max(area.y + 2.f, pointer_.y - 6.f - height());
    return {std::round(x - area.x), std::round(y - area.y)};
}

std::vector<std::string> ToolTipPresenter::wrap_text(const std::string& text) {
    TextLayoutOptions opts{"Segoe UI", kFontSize, FontWeight::Normal, FontStyle::Normal, TextAlignment::Left, kNaN, false};
    std::vector<std::string> result;
    std::istringstream lines_stream(text);
    std::string raw;
    while (std::getline(lines_stream, raw)) {
        if (!raw.empty() && raw.back() == '\r') raw.pop_back();
        if (TextLayoutEngine::measure_width(raw, opts) <= kMaxWidth) { result.push_back(raw); continue; }
        std::istringstream ws(raw);
        std::string word, cur;
        while (ws >> word) {
            std::string next = cur.empty() ? word : (cur + " " + word);
            if (!cur.empty() && TextLayoutEngine::measure_width(next, opts) > kMaxWidth) {
                result.push_back(cur);
                cur = word;
            } else {
                cur = next;
            }
        }
        if (!cur.empty()) result.push_back(cur);
    }
    if (result.empty()) result.push_back("");
    return result;
}

Size ToolTipPresenter::measure_core(Size) {
    return {is_nan(width()) ? 0.f : width(), is_nan(height()) ? 0.f : height()};
}

void ToolTipPresenter::render(DrawingContext& dc) {
    if (!shown_) return;
    Rect b = bounds();
    dc.fill_rect({b.x + 1.f, b.y + 2.f, b.width, b.height}, 0x22000000u, 1.f, 4.f);
    dc.fill_rect(b, 0xFFFFFFFFu, 1.f, 3.f);
    dc.stroke_rect(b, 0xFFB9C0C8u, 1.f, 3.f);
    float line_h = std::ceil(kFontSize * 1.38f);
    for (std::size_t i = 0; i < lines_.size(); ++i) {
        dc.text({b.x + kPadding, b.y + kPadding - 2.f + static_cast<float>(i) * line_h,
                 std::max(1.f, b.width - kPadding), line_h + 2.f},
                lines_[i], 0xFF202124u, kFontSize);
    }
}

// ----------------------------------------------------------------------------- InfoBar & TeachingTip

void InfoBar::close() {
    if (!is_open) return;
    is_open = false;
    closed.emit();
    invalidate_render();
}

Size InfoBar::measure_core(Size available) {
    if (!is_open) return {};
    return {is_finite(available.width) ? available.width : 240.f, 34.f};
}

void InfoBar::render(DrawingContext& dc) {
    if (!is_open) return;
    Color bg = severity == InfoBarSeverity::Error ? 0xFFFFE0E0u
             : severity == InfoBarSeverity::Warning ? 0xFFFFF4CEu
             : severity == InfoBarSeverity::Success ? 0xFFE4F7E4u
             : 0xFFE5F1FBu;
    dc.fill_rect(bounds(), bg, 1.f, 3.f);
    std::string combined = title.empty() ? message : (message.empty() ? title : title + " " + message);
    dc.text_in_box(bounds(), combined, 0xFF202124u, 13.f, 8.f, false, 600.f);
}

void TeachingTip::render(DrawingContext& dc) {
    if (!is_open()) return;
    dc.box(bounds(), 0xFFFFFFFFu, 0xFF0078D4u, 4.f);
    std::string combined = title.empty() ? subtitle : (subtitle.empty() ? title : title + " " + subtitle);
    if (!combined.empty()) dc.text_in_box(bounds(), combined, 0xFF202124u, 13.f, 8.f, false, 600.f);
}

} // namespace iui
