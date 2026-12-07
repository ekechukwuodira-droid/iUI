// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <optional>
#include <string>
#include <vector>
#include "iui/core/base/event.hpp"
#include "iui/core/controls/basic/basic.hpp"
#include "iui/core/styling/theme/theme.hpp"
#include "iui/publishing/units/units.hpp"

namespace iui::publishing {

enum class TickKind { Major, Medium, Minor };

struct RulerTick {
    double value = 0.0;
    float position = 0.0f;
    TickKind kind = TickKind::Minor;
};

/// Horizontal or vertical document ruler with 1-2-5 adaptive ticks, pointer marker, and drag-out guideline events.
class Ruler final : public Control {
public:
    explicit Ruler(Orientation orientation);

    Orientation orientation() const { return orientation_; }
    float thickness = 22.0f;
    Unit unit = Unit::Millimeter;

    float origin() const { return origin_; }
    void set_origin(float v);

    float pixels_per_unit() const { return ppu_; }
    void set_pixels_per_unit(float v);

    /// Vertical rulers count upwards (y-up, CorelDRAW default).
    bool flip_vertical() const { return flip_y_; }
    void set_flip_vertical(bool v);

    /// Pointer position along the ruler (DIPs from its start), drawn as an accent marker line.
    std::optional<float> marker() const { return marker_; }
    void set_marker(std::optional<float> m);

    Event<PointerEventArgs&> guide_drag_started;
    Event<PointerEventArgs&> guide_drag_moved;
    Event<PointerEventArgs&> guide_drag_ended;

    /// A 1-2-5 step whose spacing on screen is at least min_spacing DIPs.
    static double nice_step(float pixels_per_unit, float min_spacing);
    /// Ticks for the ruler span [0, length): majors carry labels, with 10 minors (4 for 2-steps) between.
    static std::vector<RulerTick> compute_ticks(float origin, float pixels_per_unit, float length,
                                                bool flip = false, float min_major_spacing = 64.0f);
    static std::string format_tick(double v);

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    Orientation orientation_;
    float origin_ = 0.0f;
    float ppu_ = 3.7795f;
    std::optional<float> marker_;
    bool flip_y_ = true;
    bool dragging_ = false;
    bool guiding_ = false;
};

} // namespace iui::publishing
