// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <functional>
#include <optional>
#include <vector>
#include "iui/core/base/event.hpp"
#include "iui/core/base/geometry.hpp"
#include "iui/core/controls/scrolling/scroll_viewer.hpp"
#include "iui/core/input/routing/input.hpp"
#include "iui/core/rendering/drawing/drawing.hpp"

namespace iui::publishing {

enum class CanvasPointerAction { Down, Move, Up, Cancel };

struct CanvasPointerEventArgs {
    CanvasPointerAction action = CanvasPointerAction::Move;
    Point document{};
    Point view{};
    PointerButton button = PointerButton::None;
    PointerButtons buttons = PointerButtons::None;
    bool ctrl = false, shift = false, alt = false;
    int click_count = 1;
    PointerKind kind = PointerKind::Mouse;
    float pressure = 0.5f;
    float tilt_x = 0.f, tilt_y = 0.f;
    float document_per_pixel = 1.f;
    std::vector<Point> intermediate_document_points;
    bool handled = false;
};

struct CanvasRenderContext {
    DrawingContext* drawing = nullptr;
    Matrix doc_to_view{};
    float zoom = 1.f;
    Rect visible_document{};
    Rect viewport{};

    Point to_view(Point doc) const { return doc_to_view.transform(doc); }
    Rect to_view(const Rect& doc) const {
        Point a = to_view(Point{doc.x, doc.y}), b = to_view(Point{doc.right(), doc.bottom()});
        return Rect::from_ltrb(std::min(a.x, b.x), std::min(a.y, b.y), std::max(a.x, b.x), std::max(a.y, b.y));
    }
};

class ICanvasScene {
public:
    virtual ~ICanvasScene() = default;
    virtual Rect document_bounds() const = 0;
    virtual void render(const CanvasRenderContext& context) = 0;
    virtual void on_pointer(CanvasPointerEventArgs& e) = 0;
    virtual bool on_key(KeyEventArgs& e, bool is_down) = 0;
    Event<> changed;
};

/// Document canvas host: owns zoom/pan transform, translates input into document space, and renders an ICanvasScene.
class CanvasHost final : public Control {
public:
    CanvasHost();
    ~CanvasHost() override;

    bool space_pans = true;
    bool wheel_zooms = false;
    /// Space pressed and released without panning (CorelDRAW: back and forth between the Pick tool and the last tool).
    Event<> space_tapped;
    float base_scale = 96.f / 25.4f;
    float min_zoom = 0.001f;
    float max_zoom = 10000.f;
    Color desktop_color = 0xFFE2E4E8u;
    std::optional<StandardCursor> scene_cursor;

    Point last_pointer() const { return last_pointer_; }
    std::optional<Point> last_document_pointer() const { return last_doc_pointer_; }

    Event<> view_changed;
    Event<Point> document_pointer_moved;

    /// Optional callback invoked whenever zoom/pan/pointer changes, for syncing rulers without coupling modules.
    std::function<void(const CanvasHost&)> on_sync_rulers;

    ICanvasScene* scene() const { return scene_; }
    void set_scene(ICanvasScene* scene);

    float zoom() const { return zoom_; }
    float zoom_percent() const { return zoom_ / base_scale * 100.f; }
    Point pan() const { return {pan_x_, pan_y_}; }

    Matrix doc_to_view() const { return {zoom_, 0.f, 0.f, zoom_, bounds().x + pan_x_, bounds().y + pan_y_}; }
    Point to_view(Point doc) const { return doc_to_view().transform(doc); }
    Point to_document(Point view) const { return {(view.x - bounds().x - pan_x_) / zoom_, (view.y - bounds().y - pan_y_) / zoom_}; }
    Rect visible_document() const;

    void set_view(float zoom, float pan_x, float pan_y);
    void set_zoom_percent(float percent);
    void zoom_at(Point view, float factor);
    void pan_by(float dx, float dy);
    void zoom_to_rect(const Rect& doc, float margin = 24.f);
    void zoom_to_page();
    void center_on(Point doc);
    void sync_rulers() { if (on_sync_rulers) on_sync_rulers(*this); }

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;
    void arrange_core(const Rect& r) override;

private:
    static constexpr float kMinFitSide = 120.f;
    void apply_view(float zoom, float pan_x, float pan_y);
    bool forward(CanvasPointerAction action, const PointerEventArgs& e);

    ICanvasScene* scene_ = nullptr;
    int scene_conn_ = 0;
    float zoom_ = 1.f, pan_x_ = 0.f, pan_y_ = 0.f;
    bool panning_ = false, space_held_ = false, scene_drag_ = false;
    bool space_move_pan_ = false, space_moved_ = false;
    Point pan_start_{}, pan_origin_{};
    Point last_pointer_{};
    std::optional<Point> last_doc_pointer_;
    std::optional<std::pair<Rect, float>> pending_zoom_;
    std::optional<std::pair<Rect, float>> fit_;
    Size fit_size_{};
    Rect last_bounds_{};
};

} // namespace iui::publishing
