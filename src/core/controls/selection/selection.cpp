// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/controls/selection/selection.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include "iui/core/layout/text_layout/text_layout.hpp"
#include "iui/core/rendering/icons/icons.hpp"

namespace iui {

namespace {
bool starts_with_icase(const std::string& text, const std::string& prefix) {
    if (text.size() < prefix.size()) return false;
    for (std::size_t i = 0; i < prefix.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(text[i])) != std::tolower(static_cast<unsigned char>(prefix[i])))
            return false;
    return true;
}

bool contains_icase(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) return true;
    std::string h = haystack, n = needle;
    for (char& c : h) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    for (char& c : n) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return h.find(n) != std::string::npos;
}
} // namespace

// ----------------------------------------------------------------------------- SelectorItemCollection & Selector

void SelectorItemCollection::add(std::string item) {
    items_.push_back(std::move(item));
    owner_->notify_items_changed();
}
void SelectorItemCollection::insert(std::size_t index, std::string item) {
    index = std::min(index, items_.size());
    items_.insert(items_.begin() + static_cast<std::ptrdiff_t>(index), std::move(item));
    owner_->notify_items_changed();
}
void SelectorItemCollection::set(std::size_t index, std::string item) {
    if (index >= items_.size()) return;
    items_[index] = std::move(item);
    owner_->notify_items_changed();
}
void SelectorItemCollection::remove_at(std::size_t index) {
    if (index >= items_.size()) return;
    items_.erase(items_.begin() + static_cast<std::ptrdiff_t>(index));
    owner_->notify_items_changed();
}
void SelectorItemCollection::clear() {
    if (items_.empty()) return;
    items_.clear();
    owner_->notify_items_changed();
}
int SelectorItemCollection::index_of(const std::string& item) const {
    for (std::size_t i = 0; i < items_.size(); ++i)
        if (items_[i] == item) return static_cast<int>(i);
    return -1;
}

void Selector::on_items_changed() {
    if (selected_index_ >= static_cast<int>(items_.size())) selected_index_ = -1;
    invalidate_measure();
    invalidate_render();
}

void Selector::set_selected_index(int value) {
    int v = (value < 0 || value >= static_cast<int>(items_.size())) ? -1 : value;
    if (v == selected_index_) return;
    selected_index_ = v;
    selected_index_changed.emit();
    selection_changed.emit();
    invalidate_render();
}

std::optional<std::string> Selector::selected_item() const {
    if (selected_index_ >= 0 && selected_index_ < static_cast<int>(items_.size()))
        return items_[static_cast<std::size_t>(selected_index_)];
    return std::nullopt;
}

void Selector::select_next() {
    if (!items_.empty()) set_selected_index(std::min(static_cast<int>(items_.size()) - 1, selected_index_ + 1));
}
void Selector::select_previous() {
    if (!items_.empty()) set_selected_index(std::max(0, selected_index_ - 1));
}

// ----------------------------------------------------------------------------- ItemsControl & ItemsRepeater

void ItemsControl::refresh() {
    if (!items_panel || !item_template_factory) return;
    items_panel->clear_children();
    for (std::size_t i = 0; i < items_source.size(); ++i) {
        if (auto el = item_template_factory->get_element(items_source[i], static_cast<int>(i), nullptr))
            items_panel->add_child(std::move(el));
    }
    if (content_host) content_host(items_panel);
}

void ItemsRepeater::set_viewport(double scroll_offset, double viewport_height) {
    double sz = std::max(1.0, estimated_item_height);
    double cache = std::max(0.0, cache_length) * viewport_height;
    int first = std::max(0, static_cast<int>(std::floor((scroll_offset - cache) / sz)));
    int last = std::min(static_cast<int>(items_source.size()) - 1, static_cast<int>(std::ceil((scroll_offset + viewport_height + cache) / sz)));
    bool source_changed = (realized_count_ != items_source.size());
    if (!source_changed && first == first_realized_ && last == last_realized_ && (!realized_.empty() || last < first)) return;
    realized_count_ = items_source.size();
    first_realized_ = first;
    last_realized_ = last;
    realized_.clear();
    if (item_template_factory && items_panel) {
        items_panel->clear_children();
        for (int i = first; i <= last; ++i) {
            if (auto el = item_template_factory->get_element(items_source[static_cast<std::size_t>(i)], i, nullptr)) {
                Visual* raw = items_panel->add_child(std::move(el));
                realized_[i] = raw;
            }
        }
        if (content_host && !items_panel->parent()) content_host(items_panel);
    }
    realization_changed.emit();
}

void ItemsRepeater::refresh() {
    realized_.clear();
    first_realized_ = 0;
    last_realized_ = -1;
    realized_count_ = static_cast<std::size_t>(-1);
    if (items_source.empty() || !item_template_factory || !items_panel) return;
    set_viewport(0.0, std::max(1.0, estimated_item_height * 10.0));
}

void ItemsRepeater::realize(Size available) {
    if (!item_template_factory || !items_panel) return;
    double offset = 0.0, viewport = 0.0;
    for (Visual* p = parent(); p; p = p->parent()) {
        if (auto* sv = dynamic_cast<ScrollViewer*>(p)) { offset = sv->offset().y; viewport = sv->viewport().height; break; }
    }
    if (viewport <= 0.0) viewport = (is_finite(available.height) && available.height > 0.f) ? available.height : std::max(1.0, estimated_item_height * 3.0);
    set_viewport(offset, viewport);
}

Size ItemsRepeater::measure_core(Size available) {
    realize(available);
    if (!items_panel || items_panel->parent() != this) return ItemsControl::measure_core(available);
    items_panel->measure({available.width, std::numeric_limits<float>::infinity()});
    float lead = static_cast<float>(get_offset_for_index(first_realized_));
    float ext = static_cast<float>(items_source.size()) * static_cast<float>(estimated_item_height);
    return {items_panel->desired_size().width, std::max(ext, lead + items_panel->desired_size().height)};
}

void ItemsRepeater::arrange_core(const Rect& r) {
    if (!items_panel || items_panel->parent() != this) { ItemsControl::arrange_core(r); return; }
    float lead = static_cast<float>(get_offset_for_index(first_realized_));
    items_panel->arrange({r.x, r.y + lead, r.width, items_panel->desired_size().height});
}

// ----------------------------------------------------------------------------- ListBox

ListBox::ListBox() {
    set_focusable(true);
    selection_changed.connect([this] {
        if (!changing_selection_) {
            selected_indices.clear();
            if (selected_index() >= 0) selected_indices.insert(selected_index());
            anchor_ = selected_index();
        }
        scroll_into_view(selected_index());
    });
    pointer_pressed.connect([this](PointerEventArgs& e) {
        if (!enabled() || e.button != PointerButton::Left) return;
        Rect inner = inner_rect();
        if (can_scroll() && inner.contains(e.position) && e.position.x >= inner.right() - kScrollBarWidth) {
            Rect thumb = thumb_rect();
            if (thumb.contains(e.position)) { thumb_drag_ = true; thumb_grab_offset_ = e.position.y - thumb.y; }
            else scroll_by(e.position.y < thumb.y ? -page_rows() * row_height : page_rows() * row_height);
            invalidate_render();
            e.handled = true;
            return;
        }
        int i = index_at(e.position);
        e.handled = true;
        if (i < 0) return;
        if (e.click_count == 2 && !e.ctrl && !e.shift) {
            if (selected_index() != i) select_from_input(i, false, false);
            item_activated.emit();
            return;
        }
        select_from_input(i, e.ctrl, e.shift);
    });
    pointer_moved.connect([this](PointerEventArgs& e) {
        if (thumb_drag_) {
            Rect track = track_rect(), thumb = thumb_rect();
            float travel = std::max(1.f, track.height - thumb.height);
            scroll_to((e.position.y - thumb_grab_offset_ - track.y) / travel * max_scroll());
            e.handled = true;
            return;
        }
        int i = index_at(e.position);
        if (i != hover_) { hover_ = i; invalidate_render(); }
    });
    pointer_released.connect([this](PointerEventArgs& e) {
        if (thumb_drag_ && e.button == PointerButton::Left) { thumb_drag_ = false; invalidate_render(); e.handled = true; }
    });
    pointer_exited.connect([this] { if (hover_ != -1) { hover_ = -1; invalidate_render(); } });
    pointer_wheel.connect([this](PointerEventArgs& e) {
        if (e.ctrl || e.horizontal_wheel || e.wheel_delta == 0 || !can_scroll()) return;
        scroll_by(-static_cast<float>(e.wheel_delta) / 120.f * row_height * 3.f);
        e.handled = true;
    });
    key_down.connect([this](KeyEventArgs& e) {
        if (!enabled() || items().empty()) return;
        int cur = selected_index(), target = cur;
        switch (e.key) {
            case Keys::Up: target = cur < 0 ? 0 : cur - 1; break;
            case Keys::Down: target = cur < 0 ? 0 : cur + 1; break;
            case Keys::Home: target = 0; break;
            case Keys::End: target = static_cast<int>(items().size()) - 1; break;
            case Keys::PageUp: target = cur < 0 ? 0 : cur - page_rows(); break;
            case Keys::PageDown: target = cur < 0 ? 0 : cur + page_rows(); break;
            case Keys::Enter: if (cur >= 0) { item_activated.emit(); e.handled = true; } return;
            case Keys::Space: if (multi_select && cur >= 0 && e.ctrl) { select_from_input(cur, true, false); e.handled = true; } return;
            default: return;
        }
        target = std::clamp(target, 0, static_cast<int>(items().size()) - 1);
        e.handled = true;
        if (target == cur) { scroll_into_view(target); return; }
        select_from_input(target, false, e.shift && multi_select);
    });
}

Rect ListBox::inner_rect() const {
    return {bounds().x + kPad, bounds().y + kPad, std::max(0.f, bounds().width - 2.f * kPad), std::max(0.f, bounds().height - 2.f * kPad)};
}
Rect ListBox::track_rect() const {
    Rect in = inner_rect();
    return {in.right() - kScrollBarWidth, in.y, kScrollBarWidth, in.height};
}
Rect ListBox::thumb_rect() const {
    Rect tr = track_rect();
    if (content_height() <= 0.f) return tr;
    float h = std::min(tr.height, std::max(kMinThumb, tr.height * viewport_height() / content_height()));
    float top = tr.y + (max_scroll() <= 0.f ? 0.f : (tr.height - h) * scroll_ / max_scroll());
    return {tr.x + 2.f, top, tr.width - 4.f, h};
}

void ListBox::scroll_to(float offset) {
    float s = std::clamp(offset, 0.f, max_scroll());
    if (s == scroll_) return;
    scroll_ = s;
    invalidate_render();
}

void ListBox::scroll_into_view(int index) {
    if (index < 0 || index >= static_cast<int>(items().size()) || viewport_height() <= 0.f) return;
    float top = static_cast<float>(index) * row_height;
    if (top < scroll_) scroll_to(top);
    else if (top + row_height > scroll_ + viewport_height()) scroll_to(top + row_height - viewport_height());
}

int ListBox::index_at(Point p) const {
    Rect in = inner_rect();
    if (!in.contains(p)) return -1;
    if (can_scroll() && p.x >= in.right() - kScrollBarWidth) return -1;
    int i = static_cast<int>(std::floor((p.y - in.y + scroll_) / row_height));
    return (i >= 0 && i < static_cast<int>(items().size())) ? i : -1;
}

void ListBox::on_items_changed() {
    Selector::on_items_changed();
    for (auto it = selected_indices.begin(); it != selected_indices.end();) {
        if (*it >= static_cast<int>(items().size())) it = selected_indices.erase(it);
        else ++it;
    }
    if (hover_ >= static_cast<int>(items().size())) hover_ = -1;
    if (anchor_ >= static_cast<int>(items().size())) anchor_ = -1;
    scroll_ = std::clamp(scroll_, 0.f, max_scroll());
}

void ListBox::toggle_selection(int index) {
    if (index < 0 || index >= static_cast<int>(items().size())) return;
    if (!multi_select) { set_single(index); return; }
    changing_selection_ = true;
    if (!selected_indices.insert(index).second) selected_indices.erase(index);
    raise_selection_changed();
    changing_selection_ = false;
    invalidate_render();
}

void ListBox::select_from_input(int index, bool ctrl, bool shift) {
    if (index < 0 || index >= static_cast<int>(items().size())) return;
    if (!multi_select || (!ctrl && !shift)) { set_single(index); return; }
    if (shift) {
        int from = (anchor_ >= 0 && anchor_ < static_cast<int>(items().size())) ? anchor_ : index;
        if (!ctrl) selected_indices.clear();
        for (int i = std::min(from, index); i <= std::max(from, index); ++i) selected_indices.insert(i);
        set_index_keeping_set(index);
        return;
    }
    anchor_ = index;
    if (!selected_indices.insert(index).second) selected_indices.erase(index);
    int next_idx = selected_indices.count(index) ? index : (selected_indices.empty() ? -1 : *selected_indices.rbegin());
    set_index_keeping_set(next_idx);
}

void ListBox::set_single(int index) {
    anchor_ = index;
    selected_indices.clear();
    if (index >= 0) selected_indices.insert(index);
    set_index_keeping_set(index);
    invalidate_render();
}

void ListBox::set_index_keeping_set(int index) {
    changing_selection_ = true;
    if (selected_index() != index) set_selected_index(index);
    else {
        scroll_into_view(index);
        invalidate_render();
        if (multi_select) raise_selection_changed();
    }
    changing_selection_ = false;
}

Size ListBox::measure_core(Size available) {
    TextLayoutOptions font{font_family(), font_size()};
    float widest = 0.f;
    if (is_nan(width())) {
        for (const auto& item : items().raw()) widest = std::max(widest, TextLayoutEngine::measure_width(item, font));
    }
    float w = is_nan(width()) ? std::min(std::max(120.f, widest + 12.f + kScrollBarWidth + 2.f * kPad),
                                         is_finite(available.width) ? std::max(120.f, available.width) : 1e9f) : width();
    int rows = std::clamp(static_cast<int>(items().size()), std::max(1, min_visible_rows), std::max(1, max_visible_rows));
    float h = is_nan(height()) ? static_cast<float>(rows) * row_height + 2.f * kPad : height();
    return {w, h};
}

void ListBox::render(DrawingContext& dc) {
    Rect b = bounds();
    if (b.width <= 0.f || b.height <= 0.f) return;
    scroll_ = std::clamp(scroll_, 0.f, max_scroll());
    dc.fill_rect(b, background_color, 1.f, UiMetrics::kCornerRadius);
    Rect in = inner_rect();
    bool sc = can_scroll();
    float rw = std::max(0.f, in.width - (sc ? kScrollBarWidth : 0.f));
    dc.push_clip({in.x, in.y, rw, in.height});
    int first = std::max(0, static_cast<int>(scroll_ / row_height));
    Color tc = enabled() ? text_color : disabled_text_color;
    for (int i = first; i < static_cast<int>(items().size()); ++i) {
        float y = in.y + static_cast<float>(i) * row_height - scroll_;
        if (y >= in.bottom()) break;
        Rect row{in.x, y, rw, row_height};
        bool sel = multi_select ? (selected_indices.count(i) > 0 || i == selected_index()) : (i == selected_index());
        if (sel) dc.fill_rect(row, is_focused() ? selected_color : selected_unfocused_color);
        else if (i == hover_ && enabled()) dc.fill_rect(row, hover_color);
        const std::string& t = items()[static_cast<std::size_t>(i)];
        if (!t.empty()) dc.text({row.x + 6.f, y + std::max(0.f, (row_height - font_size() - 5.f) * 0.5f),
                                 std::max(0.f, row.width - 10.f), font_size() + 5.f}, t, tc, font_size(), 400.f, font_family());
    }
    dc.pop_clip();
    if (sc) {
        dc.fill_rect(track_rect(), 0xFFF3F4F6u);
        dc.fill_rect(thumb_rect(), thumb_drag_ ? 0xFF8A939Du : 0xFFB0B7BFu);
    }
    dc.stroke_rect(b, is_focused() && enabled() ? focus_border_color : border_color, 1.f, UiMetrics::kCornerRadius);
}

// ----------------------------------------------------------------------------- ComboDropDownList & ComboBox

ComboDropDownList::ComboDropDownList(ComboBox& owner) : owner_(&owner) {
    pointer_moved.connect([this](PointerEventArgs& e) {
        int i = row_at(e.position);
        if (i != hover_ && i >= 0) set_hover(i);
        e.handled = true;
    });
    pointer_pressed.connect([](PointerEventArgs& e) { e.handled = true; });
    pointer_released.connect([this](PointerEventArgs& e) {
        if (e.button == PointerButton::Left) { pick(row_at(e.position)); e.handled = true; }
    });
    pointer_wheel.connect([this](PointerEventArgs& e) {
        scroll(e.wheel_delta > 0 ? -3 : 3);
        e.handled = true;
    });
}

int ComboDropDownList::visible_rows() const { return std::max(1, static_cast<int>((bounds().height - 4.f) / kRowHeight)); }

void ComboDropDownList::set_hover(int i) {
    if (i == hover_) return;
    hover_ = i;
    invalidate_render();
    owner_->raise_highlight_changed(i);
}

void ComboDropDownList::reset() {
    hover_ = owner_->selected_index();
    first_ = 0;
    ensure_visible(hover_);
    invalidate_measure();
    invalidate_render();
}

void ComboDropDownList::move_hover(int delta) {
    int count = static_cast<int>(owner_->items().size());
    if (count == 0) return;
    int next = std::clamp((hover_ < 0 ? owner_->selected_index() : hover_) + delta, 0, count - 1);
    ensure_visible(next);
    set_hover(next);
}

void ComboDropDownList::hover_to(int index) {
    int count = static_cast<int>(owner_->items().size());
    if (index < 0 || index >= count) return;
    ensure_visible(index);
    set_hover(index);
}

void ComboDropDownList::pick(int index) {
    int count = static_cast<int>(owner_->items().size());
    if (index < 0 || index >= count) return;
    if (index == owner_->selected_index()) owner_->close();
    else owner_->set_selected_index(index);
}

void ComboDropDownList::scroll(int rows) {
    int mx = std::max(0, static_cast<int>(owner_->items().size()) - visible_rows());
    first_ = std::clamp(first_ + rows, 0, mx);
    invalidate_render();
}

void ComboDropDownList::ensure_visible(int i) {
    if (i < 0) return;
    int rows = bounds().height > 0.f ? visible_rows() : static_cast<int>(owner_->max_drop_down_height / kRowHeight);
    if (i < first_) first_ = i;
    else if (i >= first_ + rows) first_ = i - rows + 1;
}

int ComboDropDownList::row_at(Point p) const {
    int count = static_cast<int>(owner_->items().size());
    if (!bounds().contains(p) || (count > visible_rows() && p.x >= bounds().right() - kScrollBarWidth)) return -1;
    int i = first_ + static_cast<int>((p.y - bounds().y - 2.f) / kRowHeight);
    return (i >= 0 && i < count) ? i : -1;
}

Size ComboDropDownList::measure_core(Size) {
    TextLayoutOptions font{"Segoe UI", 13.f};
    float widest = 0.f;
    for (const auto& item : owner_->items().raw()) widest = std::max(widest, TextLayoutEngine::measure_width(item, font));
    float w = std::max({owner_->bounds().width, owner_->min_drop_down_width, widest + 36.f});
    float h = std::min(static_cast<float>(owner_->items().size()) * kRowHeight, static_cast<float>(owner_->max_drop_down_height)) + 4.f;
    return {w, std::max(kRowHeight + 4.f, h)};
}

void ComboDropDownList::render(DrawingContext& dc) {
    Rect b = bounds();
    dc.fill_rect({b.x + 2.f, b.y + 3.f, b.width, b.height}, 0x22000000u, 1.f, 4.f);
    dc.fill_rect(b, 0xFFFFFFFFu, 1.f, 4.f);
    dc.stroke_rect(b, 0xFFB5BDC6u, 1.f, 4.f);
    int count = static_cast<int>(owner_->items().size());
    dc.push_clip({b.x + 1.f, b.y + 1.f, std::max(0.f, b.width - 2.f), std::max(0.f, b.height - 2.f)});
    float y = b.y + 2.f;
    for (int i = first_; i < count && y < b.bottom() - 2.f; ++i, y += kRowHeight) {
        Rect row{b.x + 2.f, y, b.width - 4.f - (count > visible_rows() ? kScrollBarWidth : 0.f), kRowHeight};
        if (i == hover_) dc.fill_rect(row, 0xFFCCE4F7u);
        else if (owner_->item_painter && i == owner_->selected_index()) dc.fill_rect(row, 0xFFE6F0FAu);
        if (owner_->item_painter) {
            if (i == owner_->selected_index()) {
                const float cy = y + kRowHeight * 0.5f;
                const auto chk = PathData().move_to(row.x + 5.f, cy).line_to(row.x + 8.5f, cy + 3.5f).line_to(row.x + 14.5f, cy - 3.5f).str();
                dc.stroke_path(chk, 0xFF0067C0u, {}, 1.6f);
            }
            owner_->item_painter(dc, {row.x + 20.f, y + 2.f, std::max(0.f, row.width - 26.f), kRowHeight - 4.f}, i);
            continue;
        }
        const std::string& item = owner_->items()[static_cast<std::size_t>(i)];
        std::string fam = item_font_family ? item_font_family(item) : std::string{};
        dc.text({row.x + 24.f, y + 3.f, std::max(0.f, row.width - 28.f), kRowHeight - 4.f},
                item, 0xFF202124u, 13.f, 400.f, fam.empty() ? "Segoe UI" : fam);
    }
    dc.pop_clip();
}

ComboBox::ComboBox() : popup_(std::make_unique<Popup>()) {
    set_focusable(true);
    popup_->owner = this;
    popup_->placement_target = this;
    popup_->placement_mode = PlacementMode::Bottom;
    popup_->dismiss_mode = OverlayDismissMode::OutsidePointerDown;
    list_ = popup_->set_content(std::make_unique<ComboDropDownList>(*this));
    popup_->closed.connect([this] { if (!destroying_) set_open_state(false); });

    key_down.connect([this](KeyEventArgs& e) {
        if (!enabled()) return;
        if (open_) {
            if (e.key == Keys::Down) { list_->move_hover(1); e.handled = true; }
            else if (e.key == Keys::Up) { list_->move_hover(-1); e.handled = true; }
            else if (e.key == Keys::Enter || e.key == Keys::Space) { list_->pick_hover(); if (open_) close(); e.handled = true; }
            else if (e.key == Keys::Escape) { close(); e.handled = true; }
            return;
        }
        if (e.key == Keys::Enter || e.key == Keys::Space || (e.key == Keys::Down && e.alt)) { open(); e.handled = true; }
        else if (e.key == Keys::Down) { select_next(); e.handled = true; }
        else if (e.key == Keys::Up) { select_previous(); e.handled = true; }
    });
    text_input.connect([this](TextInputEventArgs& e) {
        if (!enabled() || e.is_composition || e.text.empty()) return;
        typed_ += e.text;
        int i = find_prefix(typed_);
        if (i < 0 && typed_.size() > e.text.size()) { typed_ = e.text; i = find_prefix(typed_); }
        if (i >= 0) { if (open_) list_->hover_to(i); else set_selected_index(i); }
        e.handled = true;
    });
    pointer_released.connect([this](PointerEventArgs& e) {
        if (enabled() && e.is_primary()) { toggle_drop_down(); e.handled = true; }
    });
    selection_changed.connect([this] { if (open_) close(); });
}

ComboBox::~ComboBox() {
    destroying_ = true;
    open_ = false;
    if (popup_) popup_->hide();
}

void ComboBox::set_open_state(bool v) {
    if (open_ == v) return;
    open_ = v;
    drop_down_opened_changed.emit();
    if (open_) drop_down_opened.emit(); else drop_down_closed.emit();
    invalidate_measure();
    invalidate_render();
}

int ComboBox::find_prefix(const std::string& prefix) const {
    for (int i = 0; i < static_cast<int>(items().size()); ++i)
        if (starts_with_icase(items()[static_cast<std::size_t>(i)], prefix)) return i;
    return -1;
}

void ComboBox::open() {
    if (!enabled() || open_) return;
    list_->reset();
    popup_->show();
    set_open_state(true);
}

void ComboBox::close() {
    if (!open_) return;
    popup_->hide();
    set_open_state(false);
}

Size ComboBox::measure_core(Size available) {
    float widest = 0.f;
    if (is_nan(width())) {
        for (const auto& item : items().raw()) widest = std::max(widest, TextLayoutEngine::measure_width(item, TextBox::text_style()));
    }
    float w = is_nan(width()) ? std::max(80.f, widest + 2.f * TextBox::kTextPadding + 22.f) : width();
    return {is_finite(available.width) ? std::min(w, available.width) : w,
            is_nan(height()) ? (is_finite(available.height) ? std::min(26.f, available.height) : 26.f) : height()};
}

void ComboBox::render(DrawingContext& dc) {
    Rect cb = bounds();
    dc.box(cb, 0xFFFFFFFFu, is_focused() ? 0xFF5B9BE6u : UiMetrics::kBoxBorder);
    // One small solid arrow pointing down, inside the box (no separate button part).
    {
        const float cx = std::round(cb.right() - 11.f) + 0.5f, cy = std::round(cb.y + cb.height * 0.5f) + 0.5f;
        PathData tri;
        tri.move_to(cx - 4.f, cy - 2.f).line_to(cx + 4.f, cy - 2.f).line_to(cx, cy + 2.5f).close();
        dc.fill_path(tri.str(), enabled() ? 0xFF3C4249u : 0xFF9AA0A6u);
    }
    if (item_painter && selected_index() >= 0) {
        dc.push_clip({cb.x + 1.f, cb.y, std::max(0.f, cb.width - 22.f), cb.height});
        item_painter(dc, {cb.x + 6.f, cb.y + 3.f, std::max(0.f, cb.width - 32.f), std::max(0.f, cb.height - 6.f)}, selected_index());
        dc.pop_clip();
    } else if (auto sel = selected_item()) {
        dc.push_clip({cb.x + 1.f, cb.y, std::max(0.f, cb.width - 22.f), cb.height});
        std::string fam = (show_item_font && list_->item_font_family) ? list_->item_font_family(*sel) : std::string{};
        dc.text_in_box({cb.x, cb.y, std::max(0.f, cb.width - 20.f), cb.height}, *sel,
                       enabled() ? 0xFF1F2328u : 0xFF9AA0A6u, UiMetrics::kFontSize, UiMetrics::kTextPadding,
                       false, 400.f, fam.empty() ? "Segoe UI" : fam);
        dc.pop_clip();
    }
}

// ----------------------------------------------------------------------------- TabItem, TabControl, TreeView, SearchBox, AutoSuggestBox

void TabItem::render(DrawingContext& dc) {
    dc.text_in_box(bounds(), header, is_selected ? 0xFF0078D4u : 0xFF202124u, 13.f, 8.f, false, is_selected ? 600.f : 400.f);
}

TabControl::TabControl() {
    selection_changed.connect([this] { tab_changed.emit(); });
}

void TreeView::select(int index) {
    if (index < 0 || index >= static_cast<int>(items_source.size())) return;
    selected_index_ = index;
    selection_changed.emit();
    invalidate_render();
}

SearchBox::SearchBox() {
    key_down.connect([this](KeyEventArgs& e) {
        if (e.key == Keys::Enter) { search_submitted.emit(); e.handled = true; }
    });
}

std::vector<std::string> AutoSuggestBox::filtered_suggestions() const {
    std::vector<std::string> out;
    for (const auto& s : suggestions) {
        if (contains_icase(s, text())) out.push_back(s);
    }
    return out;
}

void AutoSuggestBox::choose_suggestion(const std::string& value) {
    set_text(value);
    suggestion_chosen.emit();
}

} // namespace iui
