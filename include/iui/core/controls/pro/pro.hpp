// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <any>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "iui/core/animation/timeline/timeline.hpp"
#include "iui/core/base/event.hpp"
#include "iui/core/commands/core/commands.hpp"
#include "iui/core/commands/workspace/workspace.hpp"
#include "iui/core/controls/basic/basic.hpp"
#include "iui/core/controls/overlays/overlays.hpp"
#include "iui/core/rendering/icons/icons.hpp"
#include "iui/core/styling/theme/theme.hpp"
#include "iui/core/window/window.hpp"

namespace iui {

// ====================================================================== toolbox

struct ToolDefinition {
    std::string id;
    std::string label;
    std::string glyph;
    std::optional<std::string> shortcut;
    std::optional<std::string> icon;
    bool is_available = true;

    /// Vector icon name: icon if set, or the id's last segment ("tool.rectangle" -> "rectangle").
    std::string icon_name() const {
        if (icon.has_value() && !icon->empty()) return *icon;
        auto pos = id.rfind('.');
        return pos == std::string::npos ? id : id.substr(pos + 1);
    }
};

class ToolGroup {
public:
    ToolGroup(std::string id, std::vector<ToolDefinition> tools);

    const std::string& id() const { return id_; }
    std::vector<ToolDefinition>& tools() { return tools_; }
    const std::vector<ToolDefinition>& tools() const { return tools_; }
    const ToolDefinition& current() const { return tools_[current_index_]; }
    ToolDefinition& current() { return tools_[current_index_]; }
    std::size_t current_index() const { return current_index_; }
    void set_current_index(std::size_t idx);
    bool has_flyout() const { return tools_.size() > 1; }

private:
    std::string id_;
    std::vector<ToolDefinition> tools_;
    std::size_t current_index_ = 0;
};

struct ToolChangedEventArgs {
    const ToolDefinition* old_tool = nullptr;
    const ToolDefinition* tool = nullptr;
};

/// CorelDRAW-style toolbox: one button per group showing its active tool; multi-tool groups open a flyout.
class Toolbox final : public Control, public IToolTipProvider {
public:
    Toolbox();
    ~Toolbox() override { close_flyout(); }

    float button_size = 32.0f;
    float min_button_size = 26.0f;
    int long_press_ms = 450;

    const std::vector<ToolGroup>& groups() const { return groups_; }
    const ToolDefinition* active_tool() const;
    const ToolGroup* open_flyout_group() const { return open_flyout_group_.get(); }

    Event<const ToolChangedEventArgs&> tool_changed;
    Event<const ToolGroup&> flyout_opened;
    Event<const ToolDefinition&> unavailable_tool_chosen;
    Event<const ToolDefinition&> tool_double_clicked;

    float cell() const;
    int visible_group_count() const;
    bool has_overflow() const { return visible_group_count() < static_cast<int>(shown_group_indices().size()); }
    Rect overflow_rect() const { return button_rect(visible_group_count()); }
    Rect customize_rect() const;

    bool is_group_visible(std::string_view group_id) const;
    void set_group_visible(std::string_view group_id, bool visible);
    const std::set<std::string, std::less<>>& hidden_groups() const { return hidden_groups_; }

    ToolGroup& add_group(ToolGroup group);
    ToolGroup* group_of(std::string_view tool_id);
    const ToolGroup* group_of(std::string_view tool_id) const;
    const ToolDefinition* find(std::string_view tool_id) const;

    bool select_tool(std::string_view tool_id);
    int group_index_at(Point p) const;
    Rect button_rect(int slot) const;

    std::optional<std::string> tooltip_at(Point p) const override;

    void open_flyout(std::string_view group_id);
    void open_overflow();
    void open_customize();
    void close_flyout();

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    std::vector<int> shown_group_indices() const;
    void on_pressed(PointerEventArgs& e);
    void show_flyout(ToolGroup group, const Rect& anchor);
    Window* find_window() const;

    std::vector<ToolGroup> groups_;
    std::set<std::string, std::less<>> hidden_groups_;
    std::string active_tool_id_;
    UITimer long_press_;
    int hover_ = -1;
    int pressed_ = -1;
    std::unique_ptr<ToolGroup> open_flyout_group_;
    std::unique_ptr<Window> flyout_window_;
};

/// Quick-customize checklist popup opened from the '+' button at the bottom of Toolbox.
class ToolCustomizePanel final : public Control {
public:
    static constexpr float kRowHeight = 26.0f;

    explicit ToolCustomizePanel(Toolbox& owner);

    float preferred_width() const { return 230.0f; }
    float preferred_height() const;
    int row_at(Point p) const;
    void render(DrawingContext& dc) override;

private:
    Toolbox* owner_ = nullptr;
    int hover_ = -1;
};

/// Flyout list shown next to a toolbox group: icon, label, and shortcut / "coming soon".
class ToolFlyoutPanel final : public Control, public IToolTipProvider {
public:
    static constexpr float kRowHeight = 28.0f;

    ToolFlyoutPanel(Toolbox& owner, ToolGroup group);

    float preferred_width() const { return 270.0f; }
    float preferred_height() const { return static_cast<float>(group_.tools().size()) * kRowHeight + 6.0f; }
    int row_at(Point p) const;
    std::optional<std::string> tooltip_at(Point p) const override;
    void render(DrawingContext& dc) override;

private:
    Toolbox* owner_ = nullptr;
    ToolGroup group_;
    int hover_ = -1;
};

// ====================================================================== object tree

class TreeNode {
public:
    TreeNode(std::string id, std::string text) : id_(std::move(id)), text(std::move(text)) {}

    const std::string& id() const { return id_; }
    std::string text;
    std::optional<std::string> glyph;
    std::optional<std::uint32_t> swatch;
    std::vector<std::shared_ptr<TreeNode>> children;
    bool is_expanded = true;
    bool is_visible = true;
    bool is_locked = false;
    bool is_selected = false;
    std::any tag;

    std::shared_ptr<TreeNode> add(std::shared_ptr<TreeNode> child) {
        children.push_back(child);
        return child;
    }

private:
    std::string id_;
};

struct TreeRow {
    TreeNode* node = nullptr;
    int depth = 0;
};

struct TreeNodeEventArgs {
    TreeNode* node = nullptr;
};

/// Hierarchical tree with expand/collapse, optional visibility/lock columns, and Ctrl-click multi-selection.
class ObjectTree final : public Control {
public:
    enum class Part { None, Expander, Content, Visibility, Lock };

    ObjectTree();

    std::vector<std::shared_ptr<TreeNode>> roots;
    float row_height = 22.0f;
    float indent = 16.0f;
    bool show_state_columns = true;

    Event<> selection_changed;
    Event<const TreeNodeEventArgs&> visibility_toggled;
    Event<const TreeNodeEventArgs&> lock_toggled;
    Event<const TreeNodeEventArgs&> expanded;
    Event<const TreeNodeEventArgs&> node_activated;

    std::vector<TreeRow> rows() const;
    std::vector<TreeNode*> all_nodes() const;
    std::vector<TreeNode*> selected() const;
    TreeNode* find(std::string_view id) const;

    void scroll_by(float delta);
    void refresh() { invalidate_render(); }
    int row_index_at(Point p) const;
    Part part_at(Point p, TreeNode*& out_node) const;
    void select(TreeNode* node, bool add = false);

    void render(DrawingContext& dc) override;

private:
    float state_width() const { return show_state_columns ? 44.0f : 0.0f; }
    void on_pressed(PointerEventArgs& e);

    float scroll_ = 0.0f;
};

// ====================================================================== status bar

struct StatusSegment {
    std::string id;
    /// DIPs; NaN shares remaining width with other NaN segments.
    float width = std::numeric_limits<float>::quiet_NaN();
    std::string text;
    std::optional<std::uint32_t> fill_swatch;
    std::optional<std::uint32_t> outline_swatch;

    explicit StatusSegment(std::string id_, float width_ = std::numeric_limits<float>::quiet_NaN())
        : id(std::move(id_)), width(width_) {}
};

class SegmentedStatusBar final : public Control {
public:
    float bar_height = 24.0f;

    const std::vector<StatusSegment>& segments() const { return segments_; }
    StatusSegment& add(StatusSegment seg);
    StatusSegment* find(std::string_view id);
    const StatusSegment* find(std::string_view id) const;
    StatusSegment* operator[](std::string_view id) { return find(id); }

    void set_text(std::string_view id, std::string text);
    void set_swatches(std::string_view id, std::optional<std::uint32_t> fill, std::optional<std::uint32_t> outline);
    std::vector<Rect> segment_rects() const;

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    static void draw_swatch(DrawingContext& dc, const Rect& r, std::uint32_t c, bool outline = false);
    std::vector<StatusSegment> segments_;
};

// ====================================================================== property bar

/// Context-switching property bar: registers factories per context, caches built bars, and swaps cleanly.
class PropertyBar final : public Visual {
public:
    float bar_height = 36.0f;
    bool cache_bars = true;

    const std::optional<std::string>& current_context() const { return current_context_; }
    Visual* current_content() const { return current_; }
    Event<const std::string&> context_changed;

    void register_context(std::string context, std::function<std::unique_ptr<Visual>()> factory);
    bool has(std::string_view context) const;
    bool show_context(std::string_view context, std::string_view fallback = {});
    void reset();

protected:
    Size measure_core(Size available) override;
    void arrange_core(const Rect& r) override;

private:
    struct CaseInsensitiveLess {
        using is_transparent = void;
        bool operator()(std::string_view a, std::string_view b) const;
    };

    std::map<std::string, std::function<std::unique_ptr<Visual>()>, CaseInsensitiveLess> factories_;
    std::map<std::string, std::unique_ptr<Visual>, CaseInsensitiveLess> cached_;
    std::optional<std::string> current_context_;
    Visual* current_ = nullptr;
};

// ====================================================================== icon button & command toolbar

/// Flat toolbar button rendering a vector icon from Icons with hover, pressed, checked, and disabled states.
class IconButton final : public Control {
public:
    IconButton();

    const std::optional<std::string>& icon() const { return icon_; }
    void set_icon(std::optional<std::string> name);

    bool is_toggle = false;
    bool is_checked() const { return checked_; }
    void set_checked(bool v);

    float size = 26.0f;
    Event<> clicked;
    void perform_click();

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    bool hover_ = false;
    bool pressed_ = false;
    bool checked_ = false;
    std::optional<std::string> icon_;
};

/// Horizontal command toolbar built from a ToolbarDefinition; syncs enabled/checked states from CommandRegistry.
class CommandToolbar final : public Visual {
public:
    struct Entry {
        UICommand* command = nullptr;
        Visual* button = nullptr;
        int state_sub_id = 0;
    };

    CommandToolbar(ToolbarDefinition definition, CommandRegistry& registry, ShortcutDispatcher* shortcuts = nullptr);
    ~CommandToolbar() override;

    const ToolbarDefinition& definition() const { return definition_; }
    ToolbarDefinition& definition() { return definition_; }
    ShortcutDispatcher* shortcuts() const { return shortcuts_; }
    const std::vector<Entry>& buttons() const { return buttons_; }

    void rebuild();
    void refresh_state();

protected:
    /// The toolbar is as large as its row of buttons (a plain Visual would report 0 x 0).
    Size measure_core(Size available) override;

private:
    void disconnect_all();

    ToolbarDefinition definition_;
    CommandRegistry* registry_ = nullptr;
    ShortcutDispatcher* shortcuts_ = nullptr;
    StackPanel* row_ = nullptr;
    std::vector<Entry> buttons_;
};

} // namespace iui
