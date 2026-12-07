// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/animation/timeline/timeline.hpp"
#include <mutex>

namespace iui {

bool Timeline::sample(double elapsed_seconds) {
    if (completed_) return true;
    if (elapsed_seconds < delay_seconds) {
        tick.emit(0.f);
        return false;
    }
    double d = std::max(0.000001, duration_seconds);
    double t = elapsed_seconds - delay_seconds;
    int cycle = static_cast<int>(std::floor(t / d));
    bool finite = repeat_count > 0 && cycle >= repeat_count;
    if (finite) cycle = std::max(0, repeat_count - 1);
    float p = static_cast<float>(std::clamp((t - cycle * d) / d, 0.0, 1.0));
    if (auto_reverse && ((cycle & 1) == 1)) p = 1.f - p;
    float eased = easing ? easing(std::clamp(p, 0.f, 1.f)) : p;
    tick.emit(eased);
    if (finite) {
        completed_ = true;
        completed.emit();
    }
    return finite;
}

namespace {
std::mutex g_sched_mutex;
std::vector<AnimationClock*> g_clocks;
} // namespace

void AnimationScheduler::register_clock(AnimationClock* c) {
    if (!c) return;
    std::lock_guard<std::mutex> lock(g_sched_mutex);
    if (std::find(g_clocks.begin(), g_clocks.end(), c) == g_clocks.end()) g_clocks.push_back(c);
}

void AnimationScheduler::unregister_clock(AnimationClock* c) {
    std::lock_guard<std::mutex> lock(g_sched_mutex);
    g_clocks.erase(std::remove(g_clocks.begin(), g_clocks.end(), c), g_clocks.end());
}

void AnimationScheduler::step(double delta_seconds) {
    if (delta_seconds <= 0.0) return;
    std::vector<AnimationClock*> snapshot;
    {
        std::lock_guard<std::mutex> lock(g_sched_mutex);
        snapshot = g_clocks;
    }
    for (AnimationClock* c : snapshot) {
        if (c && c->is_running()) c->advance(delta_seconds);
    }
}

std::size_t AnimationScheduler::active_count() {
    std::lock_guard<std::mutex> lock(g_sched_mutex);
    return g_clocks.size();
}

AnimationClock::AnimationClock(std::shared_ptr<Timeline> timeline)
    : timeline_(timeline ? std::move(timeline) : std::make_shared<Timeline>()) {}

AnimationClock::~AnimationClock() { stop(); }

void AnimationClock::start() {
    if (running_) return;
    running_ = true;
    elapsed_ = 0.0;
    timeline_->reset();
    AnimationScheduler::register_clock(this);
}

void AnimationClock::stop() {
    if (!running_) return;
    running_ = false;
    AnimationScheduler::unregister_clock(this);
}

void AnimationClock::seek(double elapsed_seconds) {
    elapsed_ = elapsed_seconds;
    if (timeline_->sample(elapsed_) && running_) stop();
}

void AnimationClock::advance(double delta_seconds) {
    if (!running_) return;
    elapsed_ += delta_seconds;
    if (timeline_->sample(elapsed_)) stop();
}

std::unique_ptr<AnimationClock> AnimationExtensions::animate_opacity(Visual& v, float to, std::shared_ptr<Timeline> t) {
    float from = v.opacity();
    auto clock = std::make_unique<AnimationClock>(t);
    clock->timeline().tick.connect([&v, from, to](float p) { v.set_opacity(from + (to - from) * p); });
    clock->timeline().completed.connect([&v] { v.invalidate_render(); });
    clock->start();
    return clock;
}

std::unique_ptr<AnimationClock> AnimationExtensions::animate_transform(Visual& v, const Matrix& to, std::shared_ptr<Timeline> t) {
    Matrix from = v.render_transform();
    auto clock = std::make_unique<AnimationClock>(t);
    clock->timeline().tick.connect([&v, from, to](float p) {
        Matrix m{from.m11 + (to.m11 - from.m11) * p, from.m12 + (to.m12 - from.m12) * p,
                 from.m21 + (to.m21 - from.m21) * p, from.m22 + (to.m22 - from.m22) * p,
                 from.dx + (to.dx - from.dx) * p, from.dy + (to.dy - from.dy) * p};
        v.set_render_transform(m);
    });
    clock->start();
    return clock;
}

UITimer::~UITimer() { stop(); }

void UITimer::start(int milliseconds, std::function<void()> callback) {
    stop();
    int gen = ++generation_;
    auto tl = std::make_shared<Timeline>();
    tl->duration_seconds = std::max(0.001, static_cast<double>(milliseconds) / 1000.0);
    tl->repeat_count = 1;
    tl->completed.connect([this, gen, cb = std::move(callback)] {
        if (gen == generation_ && cb) cb();
    });
    clock_ = std::make_unique<AnimationClock>(std::move(tl));
    clock_->start();
}

void UITimer::stop() {
    ++generation_;
    if (clock_) { clock_->stop(); clock_.reset(); }
}

} // namespace iui
