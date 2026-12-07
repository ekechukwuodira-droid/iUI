// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/controls/dialogs/dialogs.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <set>
#include <stdexcept>

namespace iui {

namespace {

bool iequals(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) return false;
    }
    return true;
}

bool icontains(std::string_view haystack, std::string_view needle) {
    if (needle.empty()) return true;
    if (needle.size() > haystack.size()) return false;
    for (std::size_t i = 0; i + needle.size() <= haystack.size(); ++i) {
        bool ok = true;
        for (std::size_t j = 0; j < needle.size(); ++j) {
            if (std::tolower(static_cast<unsigned char>(haystack[i + j])) !=
                std::tolower(static_cast<unsigned char>(needle[j]))) {
                ok = false;
                break;
            }
        }
        if (ok) return true;
    }
    return false;
}

std::string trim_copy(std::string_view s) {
    std::size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    std::size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return std::string(s.substr(a, b - a));
}

bool iless(std::string_view a, std::string_view b) {
    std::size_t n = std::min(a.size(), b.size());
    for (std::size_t i = 0; i < n; ++i) {
        unsigned char ca = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(a[i])));
        unsigned char cb = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(b[i])));
        if (ca != cb) return ca < cb;
    }
    return a.size() < b.size();
}

} // namespace

// ====================================================================== Dialog / ContentDialog

void Dialog::accept() {
    result_ = DialogResult::Accept;
    result_changed.emit();
    close();
}

void Dialog::cancel() {
    result_ = DialogResult::Cancel;
    result_changed.emit();
    close();
}

void ContentDialog::click_primary() {
    primary_button_click.emit();
    accept();
}

void ContentDialog::click_secondary() {
    secondary_button_click.emit();
}

void ContentDialog::click_close() {
    close_button_click.emit();
    cancel();
}

void ContentDialog::render(DrawingContext& dc) {
    dc.box(bounds(), ProTheme::white, ProTheme::border, 6.0f);
    if (!title.empty()) {
        dc.text({bounds().x + 14.0f, bounds().y + 10.0f, std::max(0.0f, bounds().width - 28.0f), 24.0f},
                title, ProTheme::text, 15.0f, 600);
    }
}

// ====================================================================== OptionsModel / OptionsDialog

OptionsPage& OptionsModel::add(OptionsPage page) {
    if (find(page.id)) throw std::invalid_argument("Duplicate options page '" + page.id + "'.");
    if (page.parent_id.has_value() && !find(*page.parent_id)) {
        throw std::invalid_argument("Unknown parent page '" + *page.parent_id + "'.");
    }
    pages_.push_back(std::make_unique<OptionsPage>(std::move(page)));
    return *pages_.back();
}

std::vector<OptionsPage*> OptionsModel::children(const std::optional<std::string>& parent_id) const {
    std::vector<OptionsPage*> out;
    for (const auto& p : pages_) {
        if (p->parent_id == parent_id) out.push_back(p.get());
    }
    return out;
}

OptionsPage* OptionsModel::find(std::string_view id) const {
    for (const auto& p : pages_) {
        if (p->id == id) return p.get();
    }
    return nullptr;
}

bool OptionsModel::select(std::string_view id) {
    OptionsPage* p = find(id);
    if (!p) return false;
    if (!p->built_ && p->build) {
        p->owned_content_ = p->build();
        p->content_ptr_ = p->owned_content_.get();
        p->built_ = true;
    }
    if (selected_ == p) return true;
    selected_ = p;
    selection_changed.emit();
    return true;
}

std::vector<OptionsPage*> OptionsModel::search(std::string_view text) const {
    std::string q = trim_copy(text);
    if (q.empty()) {
        std::vector<OptionsPage*> all;
        all.reserve(pages_.size());
        for (const auto& p : pages_) all.push_back(p.get());
        return all;
    }
    std::set<const OptionsPage*> hits;
    for (const auto& p : pages_) {
        bool match = icontains(p->title, q);
        if (!match) {
            for (const auto& kw : p->keywords) {
                if (icontains(kw, q)) { match = true; break; }
            }
        }
        if (match) hits.insert(p.get());
    }
    std::vector<const OptionsPage*> seeds(hits.begin(), hits.end());
    for (const OptionsPage* h : seeds) {
        auto parent_id = h->parent_id;
        while (parent_id.has_value()) {
            OptionsPage* pp = find(*parent_id);
            if (!pp) break;
            hits.insert(pp);
            parent_id = pp->parent_id;
        }
    }
    std::vector<OptionsPage*> out;
    for (const auto& p : pages_) {
        if (hits.count(p.get())) out.push_back(p.get());
    }
    return out;
}

void OptionsModel::apply() {
    for (const auto& p : pages_) {
        if (p->built_ && p->apply) p->apply();
    }
    applied.emit();
}

void OptionsModel::cancel() {
    for (const auto& p : pages_) {
        if (p->built_ && p->revert) p->revert();
    }
}

std::unique_ptr<Visual> OptionsDialog::build_view(OptionsModel& model, std::function<void(DialogResult)> close) {
    struct OptionsViewHost final : public Grid {
        OptionsModel* model = nullptr;
        Border* host = nullptr;
        OptionsPage* mounted_page = nullptr;
        int sel_sub = 0;

        ~OptionsViewHost() override {
            unmount_current();
            if (model && sel_sub != 0) model->selection_changed.disconnect(sel_sub);
        }

        void unmount_current() {
            if (mounted_page && host && host->child()) {
                mounted_page->owned_content_ = host->take_content();
                mounted_page->content_ptr_ = mounted_page->owned_content_.get();
            }
            mounted_page = nullptr;
        }

        void mount_selected() {
            unmount_current();
            if (!model || !host) return;
            OptionsPage* sel = model->selected();
            if (sel && sel->owned_content_) {
                host->set_child(std::move(sel->owned_content_));
                sel->content_ptr_ = host->child();
                mounted_page = sel;
            }
            host->invalidate_measure();
        }
    };

    auto root = std::make_unique<OptionsViewHost>();
    root->model = &model;
    root->column_definitions = {GridLength::pixel(220.0f), GridLength::star()};
    root->row_definitions = {GridLength::pixel(34.0f), GridLength::star(), GridLength::pixel(44.0f)};

    auto search = std::make_unique<TextBox>();
    search->placeholder_text = "Search options";
    search->set_margin({6.0f, 6.0f, 6.0f, 2.0f});
    Grid::set_row(*search, 0);

    auto tree = std::make_unique<ObjectTree>();
    tree->set_margin({6.0f, 2.0f, 6.0f, 6.0f});
    tree->show_state_columns = false;
    Grid::set_row(*tree, 1);

    auto host = std::make_unique<Border>();
    host->set_background(ProTheme::white);
    host->set_margin({0.0f, 6.0f, 6.0f, 6.0f});
    Grid::set_row(*host, 1);
    Grid::set_column(*host, 1);

    auto buttons = std::make_unique<StackPanel>(Orientation::Horizontal);
    buttons->set_margin({6.0f, 6.0f, 6.0f, 6.0f});
    Grid::set_row(*buttons, 2);
    Grid::set_column(*buttons, 1);

    auto ok = std::make_unique<Button>("OK"); ok->set_width(90.0f);
    auto cancel = std::make_unique<Button>("Cancel"); cancel->set_width(90.0f);
    auto apply = std::make_unique<Button>("Apply"); apply->set_width(90.0f);

    ok->clicked.connect([&model, close]() { model.apply(); if (close) close(DialogResult::Accept); });
    cancel->clicked.connect([&model, close]() { model.cancel(); if (close) close(DialogResult::Cancel); });
    apply->clicked.connect([&model]() { model.apply(); });

    buttons->add_child(std::move(ok));
    buttons->add_child(std::move(cancel));
    buttons->add_child(std::move(apply));

    auto* search_ptr = static_cast<TextBox*>(root->add_child(std::move(search)));
    auto* tree_ptr = static_cast<ObjectTree*>(root->add_child(std::move(tree)));
    auto* host_ptr = static_cast<Border*>(root->add_child(std::move(host)));
    root->add_child(std::move(buttons));
    root->host = host_ptr;

    auto fill = [&model, tree_ptr](std::string_view filter) {
        tree_ptr->roots.clear();
        auto visible_vec = model.search(filter);
        std::set<OptionsPage*> visible(visible_vec.begin(), visible_vec.end());
        auto make_node = [&](auto&& self, OptionsPage* p) -> std::shared_ptr<TreeNode> {
            auto n = std::make_shared<TreeNode>(p->id, p->title);
            n->tag = p;
            n->is_selected = (p == model.selected());
            for (OptionsPage* c : model.children(p->id)) {
                if (visible.count(c)) n->add(self(self, c));
            }
            return n;
        };
        for (OptionsPage* p : model.children(std::nullopt)) {
            if (visible.count(p)) tree_ptr->roots.push_back(make_node(make_node, p));
        }
        tree_ptr->refresh();
    };
    fill("");

    search_ptr->text_changed.connect([search_ptr, fill]() { fill(search_ptr->text()); });
    tree_ptr->selection_changed.connect([&model, tree_ptr]() {
        auto sel = tree_ptr->selected();
        if (!sel.empty() && sel[0]->tag.type() == typeid(OptionsPage*)) {
            OptionsPage* p = std::any_cast<OptionsPage*>(sel[0]->tag);
            if (p) model.select(p->id);
        }
    });

    OptionsViewHost* raw_root = root.get();
    root->sel_sub = model.selection_changed.connect([raw_root]() { raw_root->mount_selected(); });

    auto top_pages = model.children(std::nullopt);
    if (!model.selected() && !top_pages.empty()) {
        model.select(top_pages[0]->id);
    } else if (model.selected()) {
        std::string sid = model.selected()->id;
        model.select(sid);
        raw_root->mount_selected();
    }
    return root;
}

DialogResult OptionsDialog::show(Window& owner, OptionsModel& model, std::string title, int width, int height) {
    WindowOptions opts;
    opts.kind = WindowKind::Dialog;
    opts.owner = &owner;
    opts.startup_location = WindowStartupLocation::CenterOwner;
    opts.placement_key = "options";
    Window dialog(std::move(title), width, height, opts);
    dialog.set_content(build_view(model, [&dialog](DialogResult r) { dialog.set_dialog_result(r); }));
    DialogResult result = dialog.show_dialog(owner);
    if (result == DialogResult::None) model.cancel();
    return result;
}

// ====================================================================== ShortcutEditorModel

bool ShortcutEditorModel::CaseInsensitiveLess::operator()(std::string_view a, std::string_view b) const {
    return iless(a, b);
}

ShortcutEditorModel::ShortcutEditorModel(CommandRegistry& registry, WorkspaceManager& workspace)
    : registry_(&registry), workspace_(&workspace) {}

std::vector<std::string> ShortcutEditorModel::tables() const {
    std::vector<std::string> out;
    for (const auto& [name, _] : workspace_->dispatcher().tables()) out.push_back(name);
    std::sort(out.begin(), out.end(), [](const std::string& a, const std::string& b) {
        if (a == "Main" && b != "Main") return true;
        if (b == "Main" && a != "Main") return false;
        return iless(a, b);
    });
    return out;
}

ShortcutTable& ShortcutEditorModel::working(std::string_view table_name) {
    auto it = working_.find(table_name);
    if (it != working_.end()) return it->second;
    std::string key(table_name);
    auto [inserted, _] = working_.emplace(key, workspace_->dispatcher().table(key).clone());
    return inserted->second;
}

std::vector<UICommand*> ShortcutEditorModel::commands() {
    std::vector<UICommand*> out;
    std::string f = trim_copy(filter);
    std::optional<std::string> by_key;
    if (!f.empty()) {
        KeyChord parsed;
        if (KeyChord::try_parse(f, parsed)) by_key = working(table).lookup(parsed);
    }
    for (UICommand* c : registry_->all()) {
        if (category.has_value() && !category->empty() && !iequals(c->category, *category)) continue;
        if (!f.empty()) {
            bool match = icontains(c->label, f) || icontains(c->id(), f) ||
                         (by_key.has_value() && iequals(c->id(), *by_key));
            if (!match) continue;
        }
        out.push_back(c);
    }
    std::sort(out.begin(), out.end(), [](const UICommand* a, const UICommand* b) {
        if (!iequals(a->category, b->category)) return iless(a->category, b->category);
        return iless(a->label, b->label);
    });
    return out;
}

std::vector<KeyChord> ShortcutEditorModel::shortcuts_of(const UICommand* command) {
    if (!command) return {};
    auto list = working(table).gestures_for(command->id());
    std::sort(list.begin(), list.end(), [](const KeyChord& a, const KeyChord& b) {
        return a.to_string() < b.to_string();
    });
    return list;
}

std::vector<ShortcutConflict> ShortcutEditorModel::conflicts_for(const KeyChord& chord) {
    std::vector<ShortcutConflict> out;
    for (const auto& [c_chord, cmd_id] : working(table).conflicts(chord)) {
        if (selected && iequals(cmd_id, selected->id())) continue;
        out.push_back({c_chord, registry_->get(cmd_id), cmd_id});
    }
    return out;
}

std::string ShortcutEditorModel::describe_conflicts(const KeyChord& chord) {
    auto list = conflicts_for(chord);
    if (list.empty()) return "";
    std::string out = "Currently assigned to: ";
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (i > 0) out += "; ";
        out += (list[i].command ? list[i].command->label : list[i].command_id);
        out += " (" + list[i].chord.to_string() + ")";
    }
    return out;
}

bool ShortcutEditorModel::assign(const KeyChord& chord, bool replace_conflicts) {
    if (!selected) return false;
    auto conflicts = conflicts_for(chord);
    if (!conflicts.empty() && !replace_conflicts) return false;
    auto& t = working(table);
    for (const auto& c : conflicts) {
        t.unbind(c.chord);
        record({table, c.chord, std::nullopt});
    }
    t.bind(chord, selected->id());
    record({table, chord, selected->id()});
    changed.emit();
    return true;
}

bool ShortcutEditorModel::remove(const KeyChord& chord) {
    auto& t = working(table);
    if (!t.lookup(chord).has_value()) return false;
    t.unbind(chord);
    record({table, chord, std::nullopt});
    changed.emit();
    return true;
}

void ShortcutEditorModel::record(PendingShortcutChange change) {
    pending_.erase(std::remove_if(pending_.begin(), pending_.end(), [&](const PendingShortcutChange& p) {
        return iequals(p.table, change.table) && p.chord == change.chord;
    }), pending_.end());
    pending_.push_back(std::move(change));
}

void ShortcutEditorModel::apply() {
    for (const auto& p : pending_) {
        if (!p.command_id.has_value()) workspace_->remove_shortcut(p.table, p.chord);
        else workspace_->assign_shortcut(p.table, p.chord, *p.command_id);
    }
    pending_.clear();
    working_.clear();
    changed.emit();
}

void ShortcutEditorModel::discard() {
    pending_.clear();
    working_.clear();
    changed.emit();
}

void ShortcutEditorModel::reset_all() {
    workspace_->reset_to_defaults();
    discard();
}

// ====================================================================== KeyCaptureBox

KeyCaptureBox::KeyCaptureBox() {
    set_focusable(true);
    key_down.connect([this](KeyEventArgs& e) {
        if (capture(e.gesture())) e.handled = true;
    });
}

bool KeyCaptureBox::is_modifier(Keys k) {
    return k == Keys::Shift || k == Keys::Control || k == Keys::Alt ||
           k == Keys::LeftShift || k == Keys::RightShift ||
           k == Keys::LeftControl || k == Keys::RightControl ||
           k == Keys::LeftAlt || k == Keys::RightAlt ||
           k == Keys::LeftWindows || k == Keys::RightWindows;
}

std::string KeyCaptureBox::text() const {
    if (!chord_.has_value()) return "";
    return chord_->to_string() + (awaiting_second_ ? ", ..." : "");
}

bool KeyCaptureBox::capture(const KeyGesture& g) {
    if (is_modifier(g.key)) return false;
    if (awaiting_second_ && chord_.has_value()) {
        chord_ = KeyChord{chord_->first, g};
        awaiting_second_ = false;
    } else if (allow_chords && chord_.has_value() && !chord_->is_chord() &&
               g.key == Keys::OemComma && g.modifiers == ModifierKeys::None) {
        awaiting_second_ = true;
    } else {
        chord_ = KeyChord{g, std::nullopt};
    }
    invalidate_render();
    chord_changed.emit();
    return true;
}

void KeyCaptureBox::clear() {
    chord_.reset();
    awaiting_second_ = false;
    invalidate_render();
    chord_changed.emit();
}

Size KeyCaptureBox::measure_core(Size) {
    return {std::isnan(width()) ? 200.0f : width(), std::isnan(height()) ? 26.0f : height()};
}

void KeyCaptureBox::render(DrawingContext& dc) {
    dc.box(bounds(), ProTheme::white, is_focused() ? ProTheme::accent : UiMetrics::kBoxBorder);
    std::string label = (!chord_.has_value() && !awaiting_second_) ? "Press the new shortcut key" : text();
    dc.text_in_box(bounds(), label, chord_.has_value() ? ProTheme::text : ProTheme::subtle_text);
}

// ====================================================================== ShortcutEditorView

ShortcutEditorView::ShortcutEditorView(ShortcutEditorModel& model) : model_(&model) {
    auto root = std::make_unique<Grid>();
    root->column_definitions = {GridLength::star(), GridLength::pixel(280.0f)};
    root->row_definitions = {GridLength::pixel(34.0f), GridLength::star()};

    auto search = std::make_unique<TextBox>();
    search->placeholder_text = "Search commands or press a shortcut";
    Grid::set_row(*search, 0);

    auto commands = std::make_unique<ObjectTree>();
    commands->show_state_columns = false;
    Grid::set_row(*commands, 1);

    auto side = std::make_unique<StackPanel>(Orientation::Vertical);
    side->set_margin({8.0f, 0.0f, 0.0f, 0.0f});
    Grid::set_column(*side, 1);
    Grid::set_row(*side, 1);

    auto hdr1 = std::make_unique<TextVisual>("Current shortcuts:"); hdr1->set_font_size(12.0f); hdr1->font_weight = FontWeight::SemiBold;
    auto current = std::make_unique<TextVisual>(""); current->set_font_size(12.0f);
    auto hdr2 = std::make_unique<TextVisual>("New shortcut key:"); hdr2->set_font_size(12.0f); hdr2->font_weight = FontWeight::SemiBold; hdr2->set_margin({0.0f, 10.0f, 0.0f, 2.0f});
    auto capture = std::make_unique<KeyCaptureBox>();
    auto conflict = std::make_unique<TextVisual>(""); conflict->set_font_size(12.0f); conflict->set_foreground(0xFFB00020u);

    auto row = std::make_unique<StackPanel>(Orientation::Horizontal);
    row->set_margin({0.0f, 8.0f, 0.0f, 0.0f});
    auto assign = std::make_unique<Button>("Assign"); assign->set_width(80.0f);
    auto remove = std::make_unique<Button>("Delete"); remove->set_width(80.0f);
    auto reset = std::make_unique<Button>("Reset All"); reset->set_width(90.0f);

    side->add_child(std::move(hdr1));
    current_ = static_cast<TextVisual*>(side->add_child(std::move(current)));
    side->add_child(std::move(hdr2));
    capture_ = static_cast<KeyCaptureBox*>(side->add_child(std::move(capture)));
    conflict_ = static_cast<TextVisual*>(side->add_child(std::move(conflict)));

    auto* assign_ptr = static_cast<Button*>(row->add_child(std::move(assign)));
    auto* remove_ptr = static_cast<Button*>(row->add_child(std::move(remove)));
    auto* reset_ptr = static_cast<Button*>(row->add_child(std::move(reset)));
    side->add_child(std::move(row));

    search_ = static_cast<TextBox*>(root->add_child(std::move(search)));
    commands_ = static_cast<ObjectTree*>(root->add_child(std::move(commands)));
    root->add_child(std::move(side));
    add_child(std::move(root));

    search_->text_changed.connect([this]() { model_->filter = search_->text(); refresh(); });
    commands_->selection_changed.connect([this]() {
        auto sel = commands_->selected();
        if (!sel.empty() && sel[0]->tag.type() == typeid(UICommand*)) {
            model_->selected = std::any_cast<UICommand*>(sel[0]->tag);
        } else {
            model_->selected = nullptr;
        }
        show_selected();
    });
    capture_->chord_changed.connect([this]() {
        conflict_->set_text(capture_->chord().has_value() ? model_->describe_conflicts(*capture_->chord()) : "");
    });
    assign_ptr->clicked.connect([this]() {
        if (capture_->chord().has_value() && model_->assign(*capture_->chord(), true)) {
            capture_->clear();
            show_selected();
        }
    });
    remove_ptr->clicked.connect([this]() {
        auto list = model_->shortcuts_of(model_->selected);
        if (!list.empty()) {
            model_->remove(list[0]);
            show_selected();
        }
    });
    reset_ptr->clicked.connect([this]() {
        model_->reset_all();
        show_selected();
    });
    refresh();
}

void ShortcutEditorView::refresh() {
    commands_->roots.clear();
    std::map<std::string, std::shared_ptr<TreeNode>> cats;
    std::vector<std::string> cat_order;
    for (UICommand* c : model_->commands()) {
        auto it = cats.find(c->category);
        if (it == cats.end()) {
            auto cat = std::make_shared<TreeNode>("cat:" + c->category, c->category);
            cats[c->category] = cat;
            cat_order.push_back(c->category);
        }
        auto leaf = std::make_shared<TreeNode>(c->id(), c->label);
        leaf->tag = c;
        leaf->is_selected = (c == model_->selected);
        cats[c->category]->add(std::move(leaf));
    }
    for (const auto& k : cat_order) commands_->roots.push_back(cats[k]);
    commands_->refresh();
    show_selected();
}

void ShortcutEditorView::show_selected() {
    auto keys = model_->shortcuts_of(model_->selected);
    if (!model_->selected) {
        current_->set_text("(select a command)");
    } else if (keys.empty()) {
        current_->set_text("(none)");
    } else {
        std::string joined;
        for (std::size_t i = 0; i < keys.size(); ++i) {
            if (i > 0) joined += "\n";
            joined += keys[i].to_string();
        }
        current_->set_text(std::move(joined));
    }
}

// ====================================================================== WorkspacePageView

WorkspacePageView::WorkspacePageView(WorkspaceManager& manager, std::function<void(Workspace&)> capture_layout)
    : manager_(&manager) {
    auto stack = std::make_unique<StackPanel>(Orientation::Vertical);
    stack->set_margin({8.0f, 8.0f, 8.0f, 8.0f});

    auto hdr = std::make_unique<TextVisual>("Workspaces"); hdr->set_font_size(14.0f); hdr->font_weight = FontWeight::SemiBold;
    auto list = std::make_unique<ObjectTree>(); list->set_height(220.0f); list->show_state_columns = false;

    auto row = std::make_unique<StackPanel>(Orientation::Horizontal);
    row->set_margin({0.0f, 8.0f, 0.0f, 0.0f});
    auto name = std::make_unique<TextBox>(); name->placeholder_text = "Workspace name"; name->set_width(220.0f);
    auto save = std::make_unique<Button>("Save As"); save->set_width(90.0f);
    auto load = std::make_unique<Button>("Load"); load->set_width(80.0f);
    auto reset = std::make_unique<Button>("Reset to Defaults"); reset->set_width(140.0f);
    auto status = std::make_unique<TextVisual>(""); status->set_font_size(12.0f);

    name_ = static_cast<TextBox*>(row->add_child(std::move(name)));
    auto* save_ptr = static_cast<Button*>(row->add_child(std::move(save)));
    auto* load_ptr = static_cast<Button*>(row->add_child(std::move(load)));
    auto* reset_ptr = static_cast<Button*>(row->add_child(std::move(reset)));

    stack->add_child(std::move(hdr));
    list_ = static_cast<ObjectTree*>(stack->add_child(std::move(list)));
    stack->add_child(std::move(row));
    status_ = static_cast<TextVisual*>(stack->add_child(std::move(status)));
    add_child(std::move(stack));

    load_ptr->clicked.connect([this]() {
        auto sel = list_->selected();
        if (sel.empty()) return;
        std::string n = sel[0]->id();
        manager_->apply(manager_->load(n));
        status_->set_text("Loaded \"" + n + "\".");
    });
    save_ptr->clicked.connect([this, capture_layout]() {
        std::string trimmed = trim_copy(name_->text());
        std::string n = trimmed.empty() ? manager_->current().name : trimmed;
        manager_->current().name = n;
        if (capture_layout) capture_layout(manager_->current());
        manager_->save();
        status_->set_text("Saved \"" + n + "\".");
        refresh();
    });
    reset_ptr->clicked.connect([this]() {
        manager_->reset_to_defaults();
        status_->set_text("Shortcuts and toolbars reset to defaults.");
    });
    refresh();
}

void WorkspacePageView::refresh() {
    list_->roots.clear();
    for (const auto& n : manager_->available()) {
        auto node = std::make_shared<TreeNode>(n, n);
        node->is_selected = (n == manager_->current().name);
        list_->roots.push_back(std::move(node));
    }
    list_->refresh();
}

} // namespace iui
