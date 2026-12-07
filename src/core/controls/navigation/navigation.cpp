// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/controls/navigation/navigation.hpp"
#include <algorithm>
#include <cmath>
#include "iui/core/text/text.hpp"

namespace iui {

namespace {

std::string any_to_label(const std::any& v) {
    if (const auto* s = std::any_cast<std::string>(&v)) return *s;
    if (const auto* cs = std::any_cast<const char*>(&v)) return *cs ? std::string(*cs) : std::string{};
    if (const auto* i = std::any_cast<int>(&v)) return std::to_string(*i);
    return {};
}

} // namespace

// ====================================================================== NavigationView

NavigationView::NavigationView() {
    set_focusable(true);
    pointer_moved.connect([this](PointerEventArgs& e) {
        if (!bounds().contains(e.position)) {
            if (hover_index_ != -1) { hover_index_ = -1; invalidate_render(); }
            return;
        }
        int idx = static_cast<int>((e.position.y - bounds().y) / std::max(1.0f, item_height));
        if (idx < 0 || idx >= static_cast<int>(items().size())) idx = -1;
        if (idx != hover_index_) { hover_index_ = idx; invalidate_render(); }
    });
    pointer_exited.connect([this]() {
        if (hover_index_ != -1) { hover_index_ = -1; invalidate_render(); }
    });
    pointer_pressed.connect([this](PointerEventArgs& e) {
        if (e.button != PointerButton::Left) return;
        int idx = static_cast<int>((e.position.y - bounds().y) / std::max(1.0f, item_height));
        if (idx >= 0 && idx < static_cast<int>(items().size())) {
            set_selected_index(idx);
            e.handled = true;
        }
    });
}

void NavigationView::set_pane_open(bool open) {
    if (pane_open_ == open) return;
    pane_open_ = open;
    pane_toggled.emit();
    invalidate_measure();
    invalidate_render();
}

Size NavigationView::measure_core(Size available) {
    float pane_w = pane_open_ ? open_pane_length : compact_pane_length;
    float w = std::isnan(width()) ? pane_w : width();
    float h = std::isnan(height()) ? std::max(available.height, static_cast<float>(items().size()) * item_height) : height();
    return {w, h};
}

void NavigationView::render(DrawingContext& dc) {
    dc.fill_rect(bounds(), ProTheme::panel);
    dc.line({bounds().right() - 0.5f, bounds().y}, {bounds().right() - 0.5f, bounds().bottom()}, ProTheme::border);
    dc.push_clip(bounds());
    for (int i = 0; i < static_cast<int>(items().size()); ++i) {
        Rect row{bounds().x + 4.0f, bounds().y + i * item_height + 2.0f, std::max(0.0f, bounds().width - 8.0f), item_height - 4.0f};
        bool sel = (i == selected_index());
        if (sel) {
            dc.fill_rect(row, ProTheme::accent_light, 1.0f, ProTheme::kRadius);
            dc.fill_rect({row.x, row.y + 6.0f, 3.0f, std::max(0.0f, row.height - 12.0f)}, ProTheme::accent, 1.0f, 1.5f);
        } else if (i == hover_index_) {
            dc.fill_rect(row, ProTheme::hover, 1.0f, ProTheme::kRadius);
        }
        std::string label = items()[static_cast<std::size_t>(i)];
        if (!pane_open_ && label.size() > 1) label = label.substr(0, 1);
        dc.text_in_box({row.x + 10.0f, row.y, std::max(0.0f, row.width - 14.0f), row.height},
                       label, sel ? ProTheme::accent : ProTheme::text, 13.0f, 0.0f);
    }
    dc.pop_clip();
}

// ====================================================================== BreadcrumbBar

BreadcrumbBar::BreadcrumbBar() {
    pointer_moved.connect([this](PointerEventArgs& e) {
        auto rects = segment_rects();
        int hit = -1;
        for (int i = 0; i < static_cast<int>(rects.size()); ++i) {
            if (rects[static_cast<std::size_t>(i)].contains(e.position)) { hit = i; break; }
        }
        if (hit != hover_index_) { hover_index_ = hit; invalidate_render(); }
    });
    pointer_exited.connect([this]() {
        if (hover_index_ != -1) { hover_index_ = -1; invalidate_render(); }
    });
    pointer_pressed.connect([this](PointerEventArgs& e) {
        if (e.button != PointerButton::Left) return;
        auto rects = segment_rects();
        for (int i = 0; i < static_cast<int>(rects.size()); ++i) {
            if (rects[static_cast<std::size_t>(i)].contains(e.position)) {
                invoke_item(i);
                e.handled = true;
                return;
            }
        }
    });
}

void BreadcrumbBar::invoke_item(int index) {
    if (index < 0 || index >= static_cast<int>(items_source.size())) return;
    last_invoked_index_ = index;
    item_invoked.emit(index);
}

std::vector<Rect> BreadcrumbBar::segment_rects() const {
    std::vector<Rect> out;
    float x = bounds().x + 4.0f;
    float h = bounds().height > 0.0f ? bounds().height : 28.0f;
    for (std::size_t i = 0; i < items_source.size(); ++i) {
        std::string label = any_to_label(items_source[i]);
        float w = TextMeasurement::width(label, TextStyle{"Segoe UI", 13.0f}) + 12.0f;
        out.push_back({x, bounds().y + 2.0f, w, std::max(0.0f, h - 4.0f)});
        x += w + 14.0f;
    }
    return out;
}

Size BreadcrumbBar::measure_core(Size) {
    float total_w = 8.0f;
    for (std::size_t i = 0; i < items_source.size(); ++i) {
        total_w += TextMeasurement::width(any_to_label(items_source[i]), TextStyle{"Segoe UI", 13.0f}) + 12.0f;
        if (i + 1 < items_source.size()) total_w += 14.0f;
    }
    return {std::isnan(width()) ? total_w : width(), std::isnan(height()) ? 28.0f : height()};
}

void BreadcrumbBar::render(DrawingContext& dc) {
    auto rects = segment_rects();
    for (std::size_t i = 0; i < items_source.size(); ++i) {
        const Rect& r = rects[i];
        bool last = (i + 1 == items_source.size());
        if (static_cast<int>(i) == hover_index_) {
            dc.fill_rect(r, ProTheme::hover, 1.0f, ProTheme::kRadius);
        }
        dc.text_in_box(r, any_to_label(items_source[i]), last ? ProTheme::text : ProTheme::subtle_text, 13.0f, 6.0f);
        if (!last) {
            dc.text_in_box({r.right(), r.y, 14.0f, r.height}, ">", ProTheme::subtle_text, 12.0f, 3.0f);
        }
    }
}

// ====================================================================== PipsPager

PipsPager::PipsPager() {
    set_focusable(true);
    key_down.connect([this](KeyEventArgs& e) {
        if (e.key == Keys::Left) { previous(); e.handled = true; }
        else if (e.key == Keys::Right) { next(); e.handled = true; }
    });
    pointer_pressed.connect([this](PointerEventArgs& e) {
        if (e.button != PointerButton::Left || number_of_pages_ <= 0) return;
        float pitch = 14.0f;
        float total = number_of_pages_ * pitch;
        float start_x = bounds().x + (bounds().width - total) * 0.5f;
        int idx = static_cast<int>((e.position.x - start_x) / pitch);
        if (idx >= 0 && idx < number_of_pages_) {
            set_selected_page_index(idx);
            e.handled = true;
        }
    });
}

void PipsPager::set_number_of_pages(int count) {
    number_of_pages_ = std::max(0, count);
    if (number_of_pages_ == 0) selected_index_ = 0;
    else if (selected_index_ >= number_of_pages_) set_selected_page_index(number_of_pages_ - 1);
    invalidate_measure();
    invalidate_render();
}

void PipsPager::set_selected_page_index(int index) {
    int max_idx = std::max(0, number_of_pages_ - 1);
    int v = std::clamp(index, 0, max_idx);
    if (selected_index_ == v) return;
    selected_index_ = v;
    page_changed.emit();
    invalidate_render();
}

void PipsPager::next() {
    if (selected_index_ < number_of_pages_ - 1) set_selected_page_index(selected_index_ + 1);
}

void PipsPager::previous() {
    if (selected_index_ > 0) set_selected_page_index(selected_index_ - 1);
}

Size PipsPager::measure_core(Size) {
    float w = std::max(1, number_of_pages_) * 14.0f + 8.0f;
    return {std::isnan(width()) ? w : width(), std::isnan(height()) ? 20.0f : height()};
}

void PipsPager::render(DrawingContext& dc) {
    if (number_of_pages_ <= 0) return;
    float pitch = 14.0f;
    float total = number_of_pages_ * pitch;
    float start_x = bounds().x + (bounds().width - total) * 0.5f;
    float cy = bounds().y + bounds().height * 0.5f;
    for (int i = 0; i < number_of_pages_; ++i) {
        bool sel = (i == selected_index_);
        float d = sel ? 8.0f : 6.0f;
        float cx = start_x + i * pitch + pitch * 0.5f;
        dc.fill_rect({cx - d * 0.5f, cy - d * 0.5f, d, d}, sel ? ProTheme::accent : ProTheme::border, 1.0f, d * 0.5f);
    }
}

} // namespace iui
