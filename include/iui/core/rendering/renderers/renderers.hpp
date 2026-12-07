// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>
#include "iui/core/base/geometry.hpp"
#include "iui/core/rendering/display_list/display_list.hpp"
#include "iui/core/rendering/drawing/drawing.hpp"
#include "iui/core/styling/templates/templates.hpp"
#include "iui/core/visual/visual.hpp"

namespace iui {

struct CompositorDiagnosticsSnapshot {
    std::int64_t frames = 0;
    std::int64_t dirty_frames = 0;
    std::int64_t full_frames = 0;
    std::int64_t recoveries = 0;
    std::int64_t failures = 0;
    int dirty_rect_count = 0;
    std::uint64_t device_generation = 0;
    int last_status = 0;
};

/// Atomic counters updated by render backends as frames are presented.
class CompositorDiagnostics {
public:
    std::atomic<std::int64_t> frames{0};
    std::atomic<std::int64_t> dirty_frames{0};
    std::atomic<std::int64_t> full_frames{0};
    std::atomic<std::int64_t> recoveries{0};
    std::atomic<std::int64_t> failures{0};
    std::atomic<int> dirty_rect_count{0};
    std::atomic<std::uint64_t> device_generation{0};
    std::atomic<int> last_status{0};

    CompositorDiagnosticsSnapshot snapshot() const {
        return {frames.load(), dirty_frames.load(), full_frames.load(), recoveries.load(),
                failures.load(), dirty_rect_count.load(), device_generation.load(), last_status.load()};
    }

    void reset() {
        frames.store(0); dirty_frames.store(0); full_frames.store(0);
        recoveries.store(0); failures.store(0); dirty_rect_count.store(0); last_status.store(0);
    }
};

class IVisualRenderer {
public:
    virtual ~IVisualRenderer() = default;
    virtual void render(Visual& root, DisplayList& list) = 0;
};

class IControlRenderer {
public:
    virtual ~IControlRenderer() = default;
    virtual bool can_render(const Visual& visual) const = 0;
    virtual void render(Visual& visual, DisplayList& list, const Matrix& transform) = 0;
};

class RendererRegistry {
public:
    void register_renderer(std::shared_ptr<IControlRenderer> renderer);
    bool try_render(Visual& visual, DisplayList& list, const Matrix& transform) const;
    void clear() { renderers_.clear(); }

private:
    std::vector<std::shared_ptr<IControlRenderer>> renderers_;
};

/// Builds a DisplayList from a Visual tree: honours visibility, opacity, clip, render_transform,
/// RendererRegistry overrides, and C++ virtual Visual::render(DrawingContext&) dispatch.
class DisplayListBuilder final : public IVisualRenderer {
public:
    RendererRegistry& registry() { return registry_; }
    const RendererRegistry& registry() const { return registry_; }
    void render(Visual& root, DisplayList& list) override;

private:
    void visit(Visual& v, DisplayList& list, const Matrix& parent);
    RendererRegistry registry_;
};

} // namespace iui
