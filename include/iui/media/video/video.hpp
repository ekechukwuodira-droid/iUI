// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <cstdint>
#include <optional>
#include "iui/media/base/types.hpp"

namespace iui::media {

enum class VideoFitMode { Fit, Fill, Stretch, ActualSize };

/// A video frame backed by a GPU RGBA surface the app uploaded with IRenderBackend::update_rgba_surface(surface_id, ...).
struct VideoFrame {
    std::uint32_t surface_id = 0;
    int width = 0, height = 0;
    float pixel_aspect = 1;
    std::int64_t presentation_ticks = 0;
};

/// Pure geometry for placing a video frame in a view.
struct VideoLayout {
    static Rect compute_destination(Size frame, float pixel_aspect, Size view, VideoFitMode mode, float zoom = 1, Point pan = {});
    /// Converts a view-space point to frame pixel coordinates (pickers, scopes, on-screen controls).
    static Point view_to_frame(Point view_point, const Rect& destination, Size frame);
    /// Centred inset rectangle, e.g. fraction 0.9 for a 90% safe area.
    static Rect safe_area(const Rect& destination, float fraction);
};

/// The program/preview monitor: fit/fill/zoom/pan, letterboxing and guide overlays. The pixel path is
/// DrawingContext::draw_rgba_surface, i.e. zero-copy inside the render backend.
/// Ctrl+wheel zooms at the cursor, middle-drag or Alt+drag pans, double-click resets.
class VideoSurface final : public MediaControl {
public:
    std::optional<VideoFrame> frame;
    VideoFitMode fit_mode = VideoFitMode::Fit;
    float zoom = 1;
    Point pan{};
    bool show_safe_areas = false, show_thirds = false, show_center_cross = false, show_info = false;
    float action_safe = 0.93f, title_safe = 0.90f;       // EBU R95
    void set_frame(std::optional<VideoFrame> f) { frame = f; invalidate_render(); }
    void reset_view() { fit_mode = VideoFitMode::Fit; zoom = 1; pan = {}; invalidate_render(); }
    Rect frame_rect() const;
    void render(DrawingContext& dc) override;
protected:
    Size preferred_size() const override { return {640, 360}; }
    bool on_pointer_down(PointerEventArgs& e, Point p) override;
    bool on_pointer_move(PointerEventArgs& e, Point p) override;
    bool on_pointer_up(PointerEventArgs& e, Point p) override;
    bool on_wheel(PointerEventArgs& e, Point p, float notches) override;
private:
    bool panning_ = false;
    Point last_{};
};

} // namespace iui::media
