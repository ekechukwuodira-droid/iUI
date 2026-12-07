// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <any>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>
#include "iui/core/base/event.hpp"
#include "iui/core/controls/basic/basic.hpp"
#include "iui/core/controls/overlays/overlays.hpp"
#include "iui/core/controls/scrolling/scroll_viewer.hpp"
#include "iui/core/controls/text/text_box.hpp"
#include "iui/core/layout/panels/panels.hpp"

namespace iui {

class Selector;

/// Observable item list for Selector controls (notifies owner on every mutation).
class SelectorItemCollection {
public:
    explicit SelectorItemCollection(Selector& owner) : owner_(&owner) {}

    std::size_t size() const { return items_.size(); }
    bool empty() const { return items_.empty(); }
    const std::string& operator[](std::size_t i) const { return items_[i]; }
    const std::vector<std::string>& raw() const { return items_; }

    void add(std::string item);
    void insert(std::size_t index, std::string item);
    void set(std::size_t index, std::string item);
    void remove_at(std::size_t index);
    void clear();
    int index_of(const std::string& item) const;

private:
    Selector* owner_ = nullptr;
    std::vector<std::string> items_;
};

/// Base class for controls that select an item by index (ListBox, ComboBox, TabControl, NavigationView).
class Selector : public Control {
public:
    Selector() : items_(*this) {}

    SelectorItemCollection& items() { return items_; }
    const SelectorItemCollection& items() const { return items_; }

    int selected_index() const { return selected_index_; }
    void set_selected_index(int value);
    std::optional<std::string> selected_item() const;

    Event<> selection_changed;
    Event<> selected_index_changed;

    void select(const std::string& item) { set_selected_index(items_.index_of(item)); }
    void select_next();
    void select_previous();
    void notify_items_changed() { on_items_changed(); }

protected:
    virtual void on_items_changed();
    void raise_selection_changed() { selection_changed.emit(); }

private:
    SelectorItemCollection items_;
    int selected_index_ = -1;
};

/// Generates child visuals from an items_source and IElementFactory.
class ItemsControl : public Control {
public:
    std::vector<std::any> items_source;
    std::shared_ptr<IElementFactory> item_template_factory;
    LayoutPanel* items_panel = nullptr;
    std::function<void(Visual*)> content_host;

    virtual void refresh();
};

/// Virtualizing items control realizing only the visible viewport + cache window.
class ItemsRepeater : public ItemsControl {
public:
    double cache_length = 2.0;
    double estimated_item_height = 24.0;

    int first_realized_index() const { return first_realized_; }
    int last_realized_index() const { return last_realized_; }
    const std::unordered_map<int, Visual*>& realized_elements() const { return realized_; }

    Event<> realization_changed;
    double get_offset_for_index(int i) const { return std::max(0, i) * estimated_item_height; }
    void set_viewport(double scroll_offset, double viewport_height);
    void refresh() override;

protected:
    Size measure_core(Size available) override;
    void arrange_core(const Rect& r) override;

private:
    void realize(Size available);
    int first_realized_ = 0;
    int last_realized_ = -1;
    std::size_t realized_count_ = static_cast<std::size_t>(-1);
    std::unordered_map<int, Visual*> realized_;
};

/// Scrolling text-row list box with single/multi selection, keyboard nav, and scrollbar thumb drag.
class ListBox final : public Selector {
public:
    ListBox();

    float row_height = 22.f;
    int min_visible_rows = 3;
    int max_visible_rows = 12;

    Color background_color = 0xFFFFFFFFu;
    Color border_color = 0xFFC8CDD3u;
    Color focus_border_color = 0xFF0067C0u;
    Color text_color = 0xFF202124u;
    Color disabled_text_color = 0xFF9AA0A6u;
    Color selected_color = 0xFFCCE4F7u;
    Color selected_unfocused_color = 0xFFE3E7ECu;
    Color hover_color = 0xFFEEF3F8u;

    bool multi_select = false;
    std::set<int> selected_indices;

    Event<> item_activated;

    float scroll_offset() const { return scroll_; }
    int hover_index() const { return hover_; }

    void toggle_selection(int index);
    void select_from_input(int index, bool ctrl, bool shift);
    void scroll_by(float delta) { scroll_to(scroll_ + delta); }
    void scroll_to(float offset);
    void scroll_into_view(int index);
    int index_at(Point p) const;

    void render(DrawingContext& dc) override;

protected:
    void on_items_changed() override;
    Size measure_core(Size available) override;

private:
    static constexpr float kScrollBarWidth = 10.f, kMinThumb = 18.f, kPad = 1.f;
    Rect inner_rect() const;
    float content_height() const { return static_cast<float>(items().size()) * row_height; }
    float viewport_height() const { return inner_rect().height; }
    float max_scroll() const { return std::max(0.f, content_height() - viewport_height()); }
    bool can_scroll() const { return max_scroll() > 0.f; }
    int page_rows() const { return std::max(1, static_cast<int>(viewport_height() / row_height) - 1); }
    Rect track_rect() const;
    Rect thumb_rect() const;
    void set_single(int index);
    void set_index_keeping_set(int index);

    float scroll_ = 0.f;
    int hover_ = -1;
    int anchor_ = -1;
    bool thumb_drag_ = false;
    float thumb_grab_offset_ = 0.f;
    bool changing_selection_ = false;
};

class ComboBox;

/// Drop-down list (or picture grid) for ComboBox.
class ComboDropDownList final : public Control {
public:
    static constexpr float kRowHeight = 24.f;

    explicit ComboDropDownList(ComboBox& owner);

    std::function<std::string(const std::string&)> item_font_family;
    int hover_index() const { return hover_; }
    int first_visible_row() const { return first_; }

    void reset();
    void move_hover(int delta);
    void hover_to(int index);
    void pick_hover() { pick(hover_); }

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    static constexpr float kScrollBarWidth = 12.f;
    int visible_rows() const;
    void set_hover(int i);
    void pick(int index);
    void scroll(int rows);
    void ensure_visible(int i);
    int row_at(Point p) const;

    ComboBox* owner_ = nullptr;
    int hover_ = -1;
    int first_ = 0;
};

/// Drop-down selection box with keyboard navigation, type-ahead prefix jump, and optional grid/custom painter.
class ComboBox final : public Selector {
public:
    ComboBox();
    ~ComboBox() override;

    ComboDropDownList& drop_down_list() { return *list_; }
    Popup& drop_down_popup() { return *popup_; }

    bool is_editable = false;
    bool is_drop_down_open() const { return open_; }
    double max_drop_down_height = 320.0;
    float min_drop_down_width = 0.f;
    bool show_item_font = false;
    int drop_down_columns = 1;
    float drop_down_cell_size = 30.f;

    std::function<void(DrawingContext&, const Rect&, int)> item_painter;
    std::function<std::optional<std::string>(int)> group_header;
    std::function<std::optional<std::string>(int)> item_tooltip;

    Event<int> highlight_changed;
    Event<> drop_down_opened_changed;
    Event<> drop_down_opened;
    Event<> drop_down_closed;

    void raise_highlight_changed(int index) { highlight_changed.emit(index); }
    int find_prefix(const std::string& prefix) const;
    void open();
    void close();
    void toggle_drop_down() { if (open_) close(); else open(); }

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    void set_open_state(bool v);

    bool open_ = false;
    bool destroying_ = false;
    std::unique_ptr<Popup> popup_;
    ComboDropDownList* list_ = nullptr;
    std::string typed_;
};

class TabItem final : public HeaderedContentControl {
public:
    explicit TabItem(std::string hdr = {}) { header = std::move(hdr); }
    bool is_selected = false;

    void render(DrawingContext& dc) override;
};

class TabControl final : public Selector {
public:
    TabControl();
    Event<> tab_changed;
};

class TreeView final : public ItemsControl {
public:
    int selected_index() const { return selected_index_; }
    Event<> selection_changed;
    void select(int index);

private:
    int selected_index_ = -1;
};

class SearchBox final : public TextBox {
public:
    SearchBox();
    const std::string& query() const { return text(); }
    void set_query(std::string q) { set_text(std::move(q)); }
    Event<> search_submitted;
};

class AutoSuggestBox final : public TextBox {
public:
    std::vector<std::string> suggestions;
    Event<> suggestion_chosen;

    std::vector<std::string> filtered_suggestions() const;
    void choose_suggestion(const std::string& value);
    void clear_suggestions() { suggestions.clear(); invalidate_render(); }
};

} // namespace iui
