// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>
#include "iui/core/base/event.hpp"
#include "iui/core/commands/core/commands.hpp"
#include "iui/core/commands/workspace/workspace.hpp"
#include "iui/core/controls/basic/basic.hpp"
#include "iui/core/controls/overlays/overlays.hpp"
#include "iui/core/controls/pro/pro.hpp"
#include "iui/core/controls/text/text_box.hpp"
#include "iui/core/layout/panels/panels.hpp"
#include "iui/core/styling/theme/theme.hpp"
#include "iui/core/window/window.hpp"

namespace iui {

// ====================================================================== inline dialogs

/// Inline overlay dialog with Accept/Cancel result.
class Dialog : public WindowLike {
public:
    DialogResult result() const { return result_; }
    Event<> result_changed;

    void accept();
    void cancel();

private:
    DialogResult result_ = DialogResult::None;
};

/// Modal content dialog with title and primary/secondary/close buttons.
class ContentDialog final : public Dialog {
public:
    std::string title;
    std::string primary_button_text = "OK";
    std::string secondary_button_text;
    std::string close_button_text = "Cancel";

    Event<> primary_button_click;
    Event<> secondary_button_click;
    Event<> close_button_click;

    void click_primary();
    void click_secondary();
    void click_close();

    void render(DrawingContext& dc) override;
};

// ====================================================================== options model & dialog

struct OptionsPage {
    std::string id;
    std::string title;
    std::function<std::unique_ptr<Visual>()> build;
    std::optional<std::string> parent_id;
    std::vector<std::string> keywords;
    std::function<void()> apply;
    std::function<void()> revert;

    /// Non-null once the page has been opened (either owned here or mounted inside OptionsDialog's host).
    bool is_built() const { return built_; }
    Visual* content() const { return content_ptr_; }

private:
    friend class OptionsModel;
    friend class OptionsDialog;
    bool built_ = false;
    Visual* content_ptr_ = nullptr;
    std::unique_ptr<Visual> owned_content_;
};

class OptionsModel {
public:
    const std::vector<std::unique_ptr<OptionsPage>>& pages() const { return pages_; }
    OptionsPage* selected() const { return selected_; }

    Event<> selection_changed;
    Event<> applied;

    OptionsPage& add(OptionsPage page);
    std::vector<OptionsPage*> children(const std::optional<std::string>& parent_id) const;
    OptionsPage* find(std::string_view id) const;

    /// Selects a page, lazily building its content on first visit.
    bool select(std::string_view id);
    /// Pages whose title or keywords match text, plus their ancestors to keep the tree connected.
    std::vector<OptionsPage*> search(std::string_view text) const;

    void apply();
    void cancel();

private:
    std::vector<std::unique_ptr<OptionsPage>> pages_;
    OptionsPage* selected_ = nullptr;
};

/// Page-tree options dialog: searchable page tree on the left, page content on the right, OK / Cancel / Apply.
class OptionsDialog {
public:
    static std::unique_ptr<Visual> build_view(OptionsModel& model, std::function<void(DialogResult)> close = {});
    static DialogResult show(Window& owner, OptionsModel& model, std::string title = "Options", int width = 820, int height = 600);
};

// ====================================================================== shortcut editor

struct PendingShortcutChange {
    std::string table;
    KeyChord chord;
    std::optional<std::string> command_id;
};

struct ShortcutConflict {
    KeyChord chord;
    UICommand* command = nullptr;
    std::string command_id;
};

/// Working-copy model for editing shortcut tables with conflict detection; commits only on apply().
class ShortcutEditorModel {
public:
    ShortcutEditorModel(CommandRegistry& registry, WorkspaceManager& workspace);

    std::string table = "Main";
    std::string filter;
    std::optional<std::string> category;
    UICommand* selected = nullptr;

    const std::vector<PendingShortcutChange>& pending() const { return pending_; }
    Event<> changed;

    std::vector<std::string> tables() const;
    std::vector<UICommand*> commands();
    std::vector<KeyChord> shortcuts_of(const UICommand* command);
    std::vector<ShortcutConflict> conflicts_for(const KeyChord& chord);
    std::string describe_conflicts(const KeyChord& chord);

    bool assign(const KeyChord& chord, bool replace_conflicts = false);
    bool remove(const KeyChord& chord);

    void apply();
    void discard();
    void reset_all();

private:
    struct CaseInsensitiveLess {
        using is_transparent = void;
        bool operator()(std::string_view a, std::string_view b) const;
    };

    ShortcutTable& working(std::string_view table_name);
    void record(PendingShortcutChange change);

    CommandRegistry* registry_ = nullptr;
    WorkspaceManager* workspace_ = nullptr;
    std::map<std::string, ShortcutTable, CaseInsensitiveLess> working_;
    std::vector<PendingShortcutChange> pending_;
};

/// Captures the next key gesture (or two-key chord via comma separator) while suppressing shortcut dispatch.
class KeyCaptureBox final : public Control, public IKeyCaptureTarget {
public:
    KeyCaptureBox();

    bool allow_chords = true;
    const std::optional<KeyChord>& chord() const { return chord_; }
    Event<> chord_changed;
    std::string text() const;

    bool capture(const KeyGesture& g);
    void clear();

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    static bool is_modifier(Keys k);

    std::optional<KeyChord> chord_;
    bool awaiting_second_ = false;
};

/// Shortcut customization page: categorized command tree, current shortcuts, capture box, and conflict readout.
class ShortcutEditorView final : public Visual {
public:
    explicit ShortcutEditorView(ShortcutEditorModel& model);
    void refresh();

private:
    void show_selected();

    ShortcutEditorModel* model_ = nullptr;
    ObjectTree* commands_ = nullptr;
    TextVisual* current_ = nullptr;
    TextVisual* conflict_ = nullptr;
    KeyCaptureBox* capture_ = nullptr;
    TextBox* search_ = nullptr;
};

/// Workspace management page: list, load, save as, and reset to defaults.
class WorkspacePageView final : public Visual {
public:
    explicit WorkspacePageView(WorkspaceManager& manager, std::function<void(Workspace&)> capture_layout = {});
    void refresh();

private:
    WorkspaceManager* manager_ = nullptr;
    ObjectTree* list_ = nullptr;
    TextBox* name_ = nullptr;
    TextVisual* status_ = nullptr;
};

} // namespace iui
