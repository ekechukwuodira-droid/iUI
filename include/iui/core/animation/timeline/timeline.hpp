// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>
#include "iui/core/app/dispatcher.hpp"
#include "iui/core/base/event.hpp"
#include "iui/core/base/geometry.hpp"
#include "iui/core/property/property.hpp"
#include "iui/core/visual/visual.hpp"

namespace iui {

using EasingFunction = std::function<float(float)>;

struct Easings {
    static constexpr float kPi = 3.14159265358979323846f;
    static float linear(float p) { return p; }
    static float quadratic_in(float p) { return p * p; }
    static float quadratic_out(float p) { return 1.f - (1.f - p) * (1.f - p); }
    static float quadratic_in_out(float p) { return p < 0.5f ? 2.f * p * p : 1.f - std::pow(-2.f * p + 2.f, 2.f) * 0.5f; }
    static float cubic_in(float p) { return p * p * p; }
    static float cubic_out(float p) { return 1.f - std::pow(1.f - p, 3.f); }
    static float cubic_in_out(float p) { return p < 0.5f ? 4.f * p * p * p : 1.f - std::pow(-2.f * p + 2.f, 3.f) * 0.5f; }
    static float sine_in(float p) { return 1.f - std::cos(p * kPi * 0.5f); }
    static float sine_out(float p) { return std::sin(p * kPi * 0.5f); }
    static float sine_in_out(float p) { return -(std::cos(kPi * p) - 1.f) * 0.5f; }
};

/// Describes timing, delay, repeat count, auto-reverse and easing for an animation.
class Timeline {
public:
    double duration_seconds = 0.25;
    double delay_seconds = 0.0;
    int repeat_count = 1;            // <= 0 means forever
    bool auto_reverse = false;
    EasingFunction easing = Easings::linear;

    Event<float> tick;
    Event<> completed;

    bool is_completed() const { return completed_; }
    void reset() { completed_ = false; }

    /// Samples the timeline at `elapsed_seconds`. Returns true when completed.
    bool sample(double elapsed_seconds);

private:
    bool completed_ = false;
};

class AnimationClock;

/// Drives active AnimationClocks and UITimers from Window::tick_all(dt) (frame-synchronized, thread-safe, deterministic).
class AnimationScheduler {
public:
    static void register_clock(AnimationClock* clock);
    static void unregister_clock(AnimationClock* clock);
    static void step(double delta_seconds);
    static std::size_t active_count();
};

class AnimationClock {
public:
    explicit AnimationClock(std::shared_ptr<Timeline> timeline);
    ~AnimationClock();
    AnimationClock(const AnimationClock&) = delete;
    AnimationClock& operator=(const AnimationClock&) = delete;

    bool is_running() const { return running_; }
    double elapsed_seconds() const { return elapsed_; }
    Timeline& timeline() { return *timeline_; }

    void start();
    void stop();
    void seek(double elapsed_seconds);
    void advance(double delta_seconds);

private:
    std::shared_ptr<Timeline> timeline_;
    double elapsed_ = 0.0;
    bool running_ = false;
};

template <class T>
class Animation {
public:
    virtual ~Animation() = default;
    T from{};
    T to{};
    std::shared_ptr<Timeline> timeline = std::make_shared<Timeline>();

    Event<T> value_changed;
    Event<> completed;

    std::unique_ptr<AnimationClock> start() {
        auto clock = std::make_unique<AnimationClock>(timeline);
        timeline->tick.connect([this](float p) { value_changed.emit(interpolate(from, to, p)); });
        timeline->completed.connect([this] { completed.emit(); });
        clock->start();
        return clock;
    }

protected:
    virtual T interpolate(const T& a, const T& b, float p) const = 0;
};

class FloatAnimation final : public Animation<float> {
protected:
    float interpolate(const float& a, const float& b, float p) const override { return a + (b - a) * p; }
};

class PointAnimation final : public Animation<Point> {
protected:
    Point interpolate(const Point& a, const Point& b, float p) const override {
        return {a.x + (b.x - a.x) * p, a.y + (b.y - a.y) * p};
    }
};

class MatrixAnimation final : public Animation<Matrix> {
protected:
    Matrix interpolate(const Matrix& a, const Matrix& b, float p) const override {
        return {a.m11 + (b.m11 - a.m11) * p, a.m12 + (b.m12 - a.m12) * p,
                a.m21 + (b.m21 - a.m21) * p, a.m22 + (b.m22 - a.m22) * p,
                a.dx + (b.dx - a.dx) * p, a.dy + (b.dy - a.dy) * p};
    }
};

/// Convenience helpers for animating Visual properties on top of the scheduler.
class AnimationExtensions {
public:
    static std::unique_ptr<AnimationClock> animate_opacity(Visual& v, float to, std::shared_ptr<Timeline> t);
    static std::unique_ptr<AnimationClock> animate_transform(Visual& v, const Matrix& to, std::shared_ptr<Timeline> t);
};

/// One-shot UI-thread timer (long-press, auto-repeat), stepped by AnimationScheduler::step(dt).
class UITimer {
public:
    UITimer() = default;
    ~UITimer();
    UITimer(const UITimer&) = delete;
    UITimer& operator=(const UITimer&) = delete;

    void start(int milliseconds, std::function<void()> callback);
    void stop();
    bool is_running() const { return clock_ && clock_->is_running(); }

private:
    std::unique_ptr<AnimationClock> clock_;
    int generation_ = 0;
};

} // namespace iui
