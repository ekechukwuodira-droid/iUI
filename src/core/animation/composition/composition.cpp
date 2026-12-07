// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/animation/composition/composition.hpp"
#include <algorithm>
#include <mutex>

namespace iui {

const TypedProperty<std::optional<DropShadow>>& Composition::drop_shadow_property() {
    static const auto p = TypedProperty<std::optional<DropShadow>>::register_attached("DropShadow", "Composition", std::nullopt);
    return p;
}

const TypedProperty<std::optional<CompositionEffectBrush>>& Composition::effect_property() {
    static const auto p = TypedProperty<std::optional<CompositionEffectBrush>>::register_attached("Effect", "Composition", std::nullopt);
    return p;
}

void Composition::set_drop_shadow(Visual& v, std::optional<DropShadow> shadow) {
    v.set_value(drop_shadow_property(), std::move(shadow));
}

std::optional<DropShadow> Composition::get_drop_shadow(const Visual& v) {
    return v.get_value(drop_shadow_property());
}

void Composition::set_effect(Visual& v, std::optional<CompositionEffectBrush> effect) {
    v.set_value(effect_property(), std::move(effect));
}

std::optional<CompositionEffectBrush> Composition::get_effect(const Visual& v) {
    return v.get_value(effect_property());
}

CompositionVisual::CompositionVisual(Visual& owner)
    : owner_(&owner), base_transform_(owner.render_transform()), base_opacity_(owner.opacity()) {}

CompositionVisual::~CompositionVisual() { stop(); }

void CompositionVisual::set_expression(CompositionProperty prop, CompositionExpression expr) {
    expressions_[prop] = std::move(expr);
}

void CompositionVisual::start() {
    if (active_) return;
    active_ = true;
    CompositionScheduler::register_visual(this);
}

void CompositionVisual::stop() {
    if (!active_) return;
    active_ = false;
    CompositionScheduler::unregister_visual(this);
}

void CompositionVisual::tick(double) {
    if (!active_ || !owner_) return;
    float opacity = base_opacity_;
    CompositionTransform ct;
    for (const auto& [k, expr] : expressions_) {
        float v = expr.value();
        switch (k) {
            case CompositionProperty::Opacity: opacity = v; break;
            case CompositionProperty::TranslationX: ct.translation.x = v; break;
            case CompositionProperty::TranslationY: ct.translation.y = v; break;
            case CompositionProperty::ScaleX: ct.scale_x = v; break;
            case CompositionProperty::ScaleY: ct.scale_y = v; break;
            case CompositionProperty::Rotation: ct.rotation = v; break;
        }
    }
    owner_->set_opacity(opacity);
    owner_->set_render_transform(base_transform_.then(ct.to_matrix()));
}

namespace {
std::mutex g_comp_mutex;
std::vector<CompositionVisual*> g_comp_visuals;
double g_frame_interval = 1.0 / 60.0;
double g_elapsed = 0.0;
std::atomic<std::int64_t> g_frame_number{0};
} // namespace

double CompositionScheduler::frame_interval_seconds() {
    std::lock_guard<std::mutex> lock(g_comp_mutex);
    return g_frame_interval;
}

void CompositionScheduler::set_frame_interval_seconds(double seconds) {
    std::lock_guard<std::mutex> lock(g_comp_mutex);
    g_frame_interval = seconds > 0.0 ? seconds : (1.0 / 60.0);
}

std::int64_t CompositionScheduler::frame_number() {
    return g_frame_number.load();
}

Event<const CompositionFrameEventArgs&>& CompositionScheduler::frame_committed() {
    static Event<const CompositionFrameEventArgs&> ev;
    return ev;
}

Event<>& CompositionTarget::rendering() {
    static Event<> ev;
    return ev;
}

void CompositionScheduler::register_visual(CompositionVisual* v) {
    if (!v) return;
    std::lock_guard<std::mutex> lock(g_comp_mutex);
    if (std::find(g_comp_visuals.begin(), g_comp_visuals.end(), v) == g_comp_visuals.end())
        g_comp_visuals.push_back(v);
}

void CompositionScheduler::unregister_visual(CompositionVisual* v) {
    std::lock_guard<std::mutex> lock(g_comp_mutex);
    g_comp_visuals.erase(std::remove(g_comp_visuals.begin(), g_comp_visuals.end(), v), g_comp_visuals.end());
}

void CompositionScheduler::pulse(double delta_seconds) {
    std::vector<CompositionVisual*> snapshot;
    double ts = 0.0;
    {
        std::lock_guard<std::mutex> lock(g_comp_mutex);
        g_elapsed += std::max(0.0, delta_seconds);
        ts = g_elapsed;
        snapshot = g_comp_visuals;
    }
    for (CompositionVisual* v : snapshot) {
        if (v && v->is_active()) v->tick(ts);
    }
    std::int64_t frame = ++g_frame_number;
    CompositionFrameEventArgs args{frame, ts, static_cast<int>(snapshot.size())};
    frame_committed().emit(args);
    CompositionTarget::rendering().emit();
}

} // namespace iui
