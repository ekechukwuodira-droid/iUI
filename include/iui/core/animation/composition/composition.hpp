// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>
#include "iui/core/animation/timeline/timeline.hpp"
#include "iui/core/base/event.hpp"
#include "iui/core/base/geometry.hpp"
#include "iui/core/rendering/display_list/display_list.hpp"
#include "iui/core/visual/visual.hpp"

namespace iui {

enum class CompositionEffect { None, Blur, DropShadow, Acrylic };

struct DropShadow {
    float offset_x = 0.f;
    float offset_y = 0.f;
    float blur_radius = 0.f;
    float spread_radius = 0.f;
    Color color = 0x80000000u;
    float opacity = 1.f;
};

struct CompositionEffectBrush {
    CompositionEffect effect = CompositionEffect::None;
    float amount = 0.f;
    Color color = 0x99000000u;
};

class CompositionAnimationGroup {
public:
    ~CompositionAnimationGroup() { stop(); }
    void add(std::unique_ptr<AnimationClock> clock) { if (clock) clocks_.push_back(std::move(clock)); }
    const std::vector<std::unique_ptr<AnimationClock>>& clocks() const { return clocks_; }
    void stop() { for (auto& c : clocks_) if (c) c->stop(); }

private:
    std::vector<std::unique_ptr<AnimationClock>> clocks_;
};

/// Attached composition effects on Visuals via DependencyProperty.
class Composition {
public:
    static const TypedProperty<std::optional<DropShadow>>& drop_shadow_property();
    static const TypedProperty<std::optional<CompositionEffectBrush>>& effect_property();

    static void set_drop_shadow(Visual& v, std::optional<DropShadow> shadow);
    static std::optional<DropShadow> get_drop_shadow(const Visual& v);
    static void set_effect(Visual& v, std::optional<CompositionEffectBrush> effect);
    static std::optional<CompositionEffectBrush> get_effect(const Visual& v);
};

enum class CompositionProperty { Opacity, TranslationX, TranslationY, ScaleX, ScaleY, Rotation };

struct CompositionExpression {
    std::function<float()> evaluate = [] { return 0.f; };
    float value() const { return evaluate ? evaluate() : 0.f; }
};

struct CompositionFrameEventArgs {
    std::int64_t frame_number = 0;
    double timestamp_seconds = 0.0;
    int active_visual_count = 0;
};

struct CompositionTransform {
    float scale_x = 1.f;
    float scale_y = 1.f;
    float rotation = 0.f;
    Point translation{};

    Matrix to_matrix() const {
        return Matrix::scaling(scale_x, scale_y)
            .then(Matrix::rotation(rotation))
            .then(Matrix::translation(translation.x, translation.y));
    }
};

class CompositionVisual {
public:
    explicit CompositionVisual(Visual& owner);
    ~CompositionVisual();
    CompositionVisual(const CompositionVisual&) = delete;
    CompositionVisual& operator=(const CompositionVisual&) = delete;

    Visual& owner() const { return *owner_; }
    bool is_active() const { return active_; }

    void set_expression(CompositionProperty prop, CompositionExpression expr);
    void start();
    void stop();
    void tick(double timestamp_seconds);

private:
    Visual* owner_ = nullptr;
    std::unordered_map<CompositionProperty, CompositionExpression> expressions_;
    Matrix base_transform_{};
    float base_opacity_ = 1.f;
    bool active_ = false;
};

/// Frame-paced composition scheduler (coalesces expression updates to one tick per frame).
class CompositionScheduler {
public:
    static double frame_interval_seconds();
    static void set_frame_interval_seconds(double seconds);
    static std::int64_t frame_number();
    static Event<const CompositionFrameEventArgs&>& frame_committed();

    static void register_visual(CompositionVisual* v);
    static void unregister_visual(CompositionVisual* v);
    static void pulse(double delta_seconds = 1.0 / 60.0);
};

class CompositionTarget {
public:
    static Event<>& rendering();
    static void register_visual(CompositionVisual* v) { CompositionScheduler::register_visual(v); }
    static void unregister_visual(CompositionVisual* v) { CompositionScheduler::unregister_visual(v); }
};

} // namespace iui
