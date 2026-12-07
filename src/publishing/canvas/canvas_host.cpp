// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/publishing/canvas/canvas_host.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace iui::publishing {

CanvasHost::CanvasHost() {
    set_focusable(true);

    pointer_pressed.connect([this](PointerEventArgs& e) {
        last_pointer_ = e.position;
        if (e.button == PointerButton::Middle || (space_held_ && e.button == PointerButton::Left)) {
            space_moved_ = true;
            panning_ = true;
            space_move_pan_ = false;
            pan_start_ = e.position;
            pan_origin_ = pan();
            set_cursor(StandardCursor::SizeAll);
            e.handled = true;
            return;
        }
        scene_drag_ = true;
        forward(CanvasPointerAction::Down, e);
        e.handled = true;
    });

    pointer_moved.connect([this](PointerEventArgs& e) {
        last_pointer_ = e.position;
        // Space held: the view follows the mouse, no button needed (the hand tool while Space is down).
        if (space_held_ && !panning_) {
            panning_ = true;
            space_move_pan_ = true;
            pan_start_ = e.position;
            pan_origin_ = pan();
            set_cursor(StandardCursor::Hand);
        }
        if (panning_) {
            if (space_move_pan_) {
                if (std::fabs(e.position.x - pan_start_.x) + std::fabs(e.position.y - pan_start_.y) > 2.f) space_moved_ = true;
                set_view(zoom_, pan_origin_.x + e.position.x - pan_start_.x, pan_origin_.y + e.position.y - pan_start_.y);
                e.handled = true;
                return;
            }
            if (e.buttons == PointerButtons::None) {
                panning_ = false;
                set_cursor(space_held_ ? std::optional<StandardCursor>(StandardCursor::SizeAll) : scene_cursor);
                return;
            }
            set_view(zoom_, pan_origin_.x + e.position.x - pan_start_.x, pan_origin_.y + e.position.y - pan_start_.y);
            e.handled = true;
            return;
        }
        Point doc = to_document(e.position);
        last_doc_pointer_ = doc;
        sync_rulers();
        document_pointer_moved.emit(doc);
        if (forward(CanvasPointerAction::Move, e)) e.handled = true;
    });

    pointer_released.connect([this](PointerEventArgs& e) {
        last_pointer_ = e.position;
        if (panning_) {
            panning_ = false;
            set_cursor(space_held_ ? std::optional<StandardCursor>(StandardCursor::SizeAll) : scene_cursor);
            e.handled = true;
            return;
        }
        if (e.buttons == PointerButtons::None) scene_drag_ = false;
        if (forward(CanvasPointerAction::Up, e)) e.handled = true;
    });

    pointer_capture_lost.connect([this] {
        if (scene_drag_) {
            PointerEventArgs cancel{};
            cancel.position = last_pointer_;
            forward(CanvasPointerAction::Cancel, cancel);
        }
        scene_drag_ = false;
        panning_ = false;
    });

    pointer_wheel.connect([this](PointerEventArgs& e) {
        if (e.wheel_delta == 0) return;
        float notches = static_cast<float>(e.wheel_delta) / 120.f;
        bool do_zoom = !e.horizontal_wheel && !e.shift && (wheel_zooms ? !e.ctrl : e.ctrl);
        if (do_zoom) zoom_at(e.position, std::pow(1.25f, notches));
        else if (e.shift || e.horizontal_wheel) pan_by((e.horizontal_wheel ? -1.f : 1.f) * notches * 60.f, 0.f);
        else pan_by(0.f, notches * 60.f);
        e.handled = true;
    });

    key_down.connect([this](KeyEventArgs& e) {
        if (space_pans && e.key == Keys::Space && !e.ctrl && !e.alt) {
            if (!space_held_) space_moved_ = false;
            space_held_ = true;
            set_cursor(StandardCursor::Hand);
            e.handled = true;
            return;
        }
        if (scene_ && scene_->on_key(e, true)) e.handled = true;
    });

    key_up.connect([this](KeyEventArgs& e) {
        if (space_pans && e.key == Keys::Space) {
            space_held_ = false;
            if (space_move_pan_) { panning_ = false; space_move_pan_ = false; }
            if (!panning_) set_cursor(scene_cursor);
            if (!space_moved_) space_tapped.emit();
            space_moved_ = false;
            e.handled = true;
            return;
        }
        if (scene_ && scene_->on_key(e, false)) e.handled = true;
    });
}

CanvasHost::~CanvasHost() {
    if (scene_ && scene_conn_ != 0) scene_->changed.disconnect(scene_conn_);
}

void CanvasHost::set_scene(ICanvasScene* scene) {
    if (scene_ == scene) return;
    if (scene_ && scene_conn_ != 0) scene_->changed.disconnect(scene_conn_);
    scene_ = scene;
    scene_conn_ = scene_ ? scene_->changed.connect([this] { invalidate_render(); }) : 0;
    invalidate_render();
}

Rect CanvasHost::visible_document() const {
    Point a = to_document({bounds().x, bounds().y});
    Point b = to_document({bounds().right(), bounds().bottom()});
    return {a.x, a.y, b.x - a.x, b.y - a.y};
}

void CanvasHost::set_view(float z, float px, float py) {
    fit_.reset();
    pending_zoom_.reset();
    apply_view(z, px, py);
}

void CanvasHost::apply_view(float z, float px, float py) {
    z = std::clamp(z, min_zoom, max_zoom);
    if (z == zoom_ && px == pan_x_ && py == pan_y_) return;
    zoom_ = z;
    pan_x_ = px;
    pan_y_ = py;
    sync_rulers();
    invalidate_render();
    view_changed.emit();
}

void CanvasHost::set_zoom_percent(float percent) {
    zoom_at({bounds().center_x(), bounds().center_y()}, percent / 100.f * base_scale / zoom_);
}

void CanvasHost::zoom_at(Point view, float factor) {
    Point doc = to_document(view);
    float z = std::clamp(zoom_ * factor, min_zoom, max_zoom);
    set_view(z, view.x - bounds().x - doc.x * z, view.y - bounds().y - doc.y * z);
}

void CanvasHost::pan_by(float dx, float dy) {
    set_view(zoom_, pan_x_ + dx, pan_y_ + dy);
}

void CanvasHost::zoom_to_rect(const Rect& doc, float margin) {
    if (bounds().width <= 2.f * margin + kMinFitSide || bounds().height <= 2.f * margin + kMinFitSide) {
        pending_zoom_ = std::make_pair(doc, margin);
        fit_.reset();
        return;
    }
    pending_zoom_.reset();
    if (doc.width <= 0.f && doc.height <= 0.f) { center_on({doc.x, doc.y}); return; }
    float w = std::max(1.f, bounds().width - 2.f * margin);
    float h = std::max(1.f, bounds().height - 2.f * margin);
    float zx = doc.width > 0.f ? (w / doc.width) : std::numeric_limits<float>::max();
    float zy = doc.height > 0.f ? (h / doc.height) : std::numeric_limits<float>::max();
    float z = std::clamp(std::min(zx, zy), min_zoom, max_zoom);
    apply_view(z, bounds().width * 0.5f - (doc.x + doc.width * 0.5f) * z,
               bounds().height * 0.5f - (doc.y + doc.height * 0.5f) * z);
    fit_ = std::make_pair(doc, margin);
    fit_size_ = {bounds().width, bounds().height};
}

void CanvasHost::zoom_to_page() {
    if (scene_) zoom_to_rect(scene_->document_bounds());
}

void CanvasHost::center_on(Point doc) {
    set_view(zoom_, bounds().width * 0.5f - doc.x * zoom_, bounds().height * 0.5f - doc.y * zoom_);
}

bool CanvasHost::forward(CanvasPointerAction action, const PointerEventArgs& e) {
    if (!scene_) return false;
    CanvasPointerEventArgs args;
    args.action = action;
    args.document = to_document(e.position);
    args.view = e.position;
    args.button = e.button;
    args.buttons = e.buttons;
    args.ctrl = e.ctrl;
    args.shift = e.shift;
    args.alt = e.alt;
    args.click_count = e.click_count;
    args.kind = e.kind;
    args.pressure = e.pressure;
    args.tilt_x = e.tilt_x;
    args.tilt_y = e.tilt_y;
    args.document_per_pixel = 1.f / zoom_;
    for (const auto& pt : e.intermediate_points) args.intermediate_document_points.push_back(to_document(pt.position));
    scene_->on_pointer(args);
    return args.handled;
}

Size CanvasHost::measure_core(Size available) {
    return {is_nan(width()) ? (is_finite(available.width) ? available.width : 400.f) : width(),
            is_nan(height()) ? (is_finite(available.height) ? available.height : 300.f) : height()};
}

void CanvasHost::arrange_core(const Rect& r) {
    Control::arrange_core(r);
    if (pending_zoom_ && r.width > 2.f * pending_zoom_->second + kMinFitSide &&
        r.height > 2.f * pending_zoom_->second + kMinFitSide) {
        last_bounds_ = r;
        auto [doc, m] = *pending_zoom_;
        zoom_to_rect(doc, m);
        return;
    }
    if (fit_ && (std::fabs(r.width - fit_size_.width) > 0.5f || std::fabs(r.height - fit_size_.height) > 0.5f)) {
        last_bounds_ = r;
        auto [doc, m] = *fit_;
        zoom_to_rect(doc, m);
        return;
    }
    if (!(last_bounds_ == r)) { last_bounds_ = r; sync_rulers(); }
}

void CanvasHost::render(DrawingContext& dc) {
    dc.fill_rect(bounds(), desktop_color);
    if (!scene_) return;
    dc.push_clip(bounds());
    scene_->render(CanvasRenderContext{&dc, doc_to_view(), zoom_, visible_document(), bounds()});
    dc.pop_clip();
}

} // namespace iui::publishing
