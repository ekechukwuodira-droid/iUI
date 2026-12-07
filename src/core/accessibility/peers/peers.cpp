// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/accessibility/peers/peers.hpp"
#include <cmath>
#include <typeinfo>
#include <unordered_map>

namespace iui {

namespace {

bool is_blank(const std::string& s) {
    for (unsigned char c : s) if (c > ' ') return false;
    return true;
}

std::unordered_map<const Visual*, std::unique_ptr<AutomationPeer>>& peer_cache() {
    static std::unordered_map<const Visual*, std::unique_ptr<AutomationPeer>> cache;
    return cache;
}

} // namespace

// ====================================================================== Selector / SelectionItem

SelectorAutomationPeer::SelectorAutomationPeer(Selector& owner)
    : AutomationPeer(owner, AutomationControlType::List), selector_(&owner) {}

std::string SelectorAutomationPeer::name() const {
    auto n = AutomationProperties::get_name(*selector_);
    return !n.empty() ? n : "List";
}

std::any SelectorAutomationPeer::get_property(AutomationProperty property) const {
    if (property == AutomationProperty::IsSelected) return selector_->selected_index() >= 0;
    if (property == AutomationProperty::Value) {
        auto item = selector_->selected_item();
        return item.has_value() ? std::any(*item) : std::any{};
    }
    return AutomationPeer::get_property(property);
}

SelectionItemAutomationPeer::SelectionItemAutomationPeer(Selector& selector, int index)
    : AutomationPeer(selector, AutomationControlType::ListItem), selector_(&selector), index_(index) {}

bool SelectionItemAutomationPeer::is_selected() const {
    return selector_->selected_index() == index_;
}

std::string SelectionItemAutomationPeer::name() const {
    if (index_ >= 0 && index_ < static_cast<int>(selector_->items().size())) {
        return selector_->items()[static_cast<std::size_t>(index_)];
    }
    return "List item";
}

std::any SelectionItemAutomationPeer::get_property(AutomationProperty property) const {
    if (property == AutomationProperty::IsSelected) return is_selected();
    return AutomationPeer::get_property(property);
}

void SelectionItemAutomationPeer::select() {
    selector_->set_selected_index(index_);
}

void SelectionItemAutomationPeer::remove_from_selection() {
    if (is_selected()) selector_->set_selected_index(-1);
}

// ====================================================================== Expander / ProgressBar / Text / VirtualizedItem

ExpandCollapseAutomationPeer::ExpandCollapseAutomationPeer(Expander& owner)
    : AutomationPeer(owner, AutomationControlType::Custom), expander_(&owner) {}

std::string ExpandCollapseAutomationPeer::name() const {
    return is_blank(expander_->header) ? "Expander" : expander_->header;
}

std::any ExpandCollapseAutomationPeer::get_property(AutomationProperty property) const {
    if (property == AutomationProperty::IsExpanded) return expander_->is_expanded();
    return AutomationPeer::get_property(property);
}

ExpandCollapseState ExpandCollapseAutomationPeer::state() const {
    return expander_->is_expanded() ? ExpandCollapseState::Expanded : ExpandCollapseState::Collapsed;
}

void ExpandCollapseAutomationPeer::expand() { expander_->set_expanded(true); }
void ExpandCollapseAutomationPeer::collapse() { expander_->set_expanded(false); }
void ExpandCollapseAutomationPeer::toggle() { expander_->toggle(); }

ProgressBarAutomationPeer::ProgressBarAutomationPeer(ProgressBar& owner)
    : AutomationPeer(owner, AutomationControlType::ProgressBar), bar_(&owner) {}

std::any ProgressBarAutomationPeer::get_property(AutomationProperty property) const {
    if (property == AutomationProperty::RangeValue) return bar_->value();
    if (property == AutomationProperty::RangeMinimum) return bar_->minimum();
    if (property == AutomationProperty::RangeMaximum) return bar_->maximum();
    return AutomationPeer::get_property(property);
}

TextAutomationPeer::TextAutomationPeer(TextVisual& owner)
    : AutomationPeer(owner, AutomationControlType::Text), visual_(&owner) {}

std::string TextAutomationPeer::name() const {
    auto n = AutomationProperties::get_name(*visual_);
    return is_blank(n) ? visual_->text() : n;
}

std::any TextAutomationPeer::get_property(AutomationProperty property) const {
    if (property == AutomationProperty::Value) return visual_->text();
    if (property == AutomationProperty::HelpText) return AutomationProperties::get_help_text(*visual_);
    if (property == AutomationProperty::AutomationId) return AutomationProperties::get_automation_id(*visual_);
    return AutomationPeer::get_property(property);
}

VirtualizedItemAutomationPeer::VirtualizedItemAutomationPeer(Visual& owner)
    : AutomationPeer(owner, AutomationControlType::ListItem) {}

// ====================================================================== Button / Toggle / TextBox / Range / ComboBox / Switch / Rating

ButtonAutomationPeer::ButtonAutomationPeer(Button& owner)
    : AutomationPeer(owner, AutomationControlType::Button), button_(&owner) {}

std::string ButtonAutomationPeer::name() const {
    auto n = AutomationPeer::name();
    return is_blank(n) ? button_->text() : n;
}

ToggleAutomationPeer::ToggleAutomationPeer(ToggleButton& owner)
    : AutomationPeer(owner, AutomationControlType::CheckBox), toggle_(&owner) {}

std::any ToggleAutomationPeer::get_property(AutomationProperty property) const {
    if (property == AutomationProperty::IsSelected) return toggle_->is_checked();
    return AutomationPeer::get_property(property);
}

TextBoxAutomationPeer::TextBoxAutomationPeer(TextBox& owner)
    : AutomationPeer(owner, AutomationControlType::Edit), text_box_(&owner) {}

std::any TextBoxAutomationPeer::get_property(AutomationProperty property) const {
    if (property == AutomationProperty::Value) return text_box_->text();
    return AutomationPeer::get_property(property);
}

void TextBoxAutomationPeer::set_value(std::string value) {
    if (!text_box_->is_read_only) text_box_->set_text(std::move(value));
}

RangeAutomationPeer::RangeAutomationPeer(RangeBase& owner)
    : AutomationPeer(owner, AutomationControlType::Custom), range_(&owner) {}

std::any RangeAutomationPeer::get_property(AutomationProperty property) const {
    if (property == AutomationProperty::RangeValue) return range_->value();
    if (property == AutomationProperty::RangeMinimum) return range_->minimum();
    if (property == AutomationProperty::RangeMaximum) return range_->maximum();
    return AutomationPeer::get_property(property);
}

ComboBoxAutomationPeer::ComboBoxAutomationPeer(ComboBox& owner)
    : SelectorAutomationPeer(owner), combo_(&owner) {}

ToggleSwitchAutomationPeer::ToggleSwitchAutomationPeer(ToggleSwitch& owner)
    : AutomationPeer(owner, AutomationControlType::CheckBox), sw_(&owner) {}

std::string ToggleSwitchAutomationPeer::name() const {
    auto n = AutomationPeer::name();
    return is_blank(n) ? sw_->header : n;
}

std::any ToggleSwitchAutomationPeer::get_property(AutomationProperty property) const {
    if (property == AutomationProperty::IsSelected) return sw_->is_checked();
    return AutomationPeer::get_property(property);
}

RatingAutomationPeer::RatingAutomationPeer(RatingControl& owner)
    : AutomationPeer(owner, AutomationControlType::Custom), rating_(&owner) {}

std::any RatingAutomationPeer::get_property(AutomationProperty property) const {
    if (property == AutomationProperty::RangeValue) return rating_->value();
    if (property == AutomationProperty::RangeMinimum) return 0;
    if (property == AutomationProperty::RangeMaximum) return rating_->max_rating;
    return AutomationPeer::get_property(property);
}

void RatingAutomationPeer::set_value(double value) {
    if (!rating_->is_read_only) rating_->set_value(static_cast<int>(std::lround(value)));
}

GenericAutomationPeer::GenericAutomationPeer(Visual& owner)
    : AutomationPeer(owner, AutomationControlType::Custom) {}

std::string GenericAutomationPeer::name() const {
    auto n = AutomationPeer::name();
    if (!n.empty()) return n;
    return typeid(owner()).name();
}

// ====================================================================== AutomationPeerFactory

AutomationPeer* AutomationPeerFactory::get_peer(Visual& owner) {
    auto& cache = peer_cache();
    if (auto it = cache.find(&owner); it != cache.end()) return it->second.get();

    std::unique_ptr<AutomationPeer> peer;
    if (auto* ts = dynamic_cast<ToggleSwitch*>(&owner)) {
        peer = std::make_unique<ToggleSwitchAutomationPeer>(*ts);
    } else if (auto* tb_btn = dynamic_cast<ToggleButton*>(&owner)) {
        peer = std::make_unique<ToggleAutomationPeer>(*tb_btn);
    } else if (auto* b = dynamic_cast<Button*>(&owner)) {
        peer = std::make_unique<ButtonAutomationPeer>(*b);
    } else if (auto* rc = dynamic_cast<RatingControl*>(&owner)) {
        peer = std::make_unique<RatingAutomationPeer>(*rc);
    } else if (auto* tb = dynamic_cast<TextBox*>(&owner)) {
        peer = std::make_unique<TextBoxAutomationPeer>(*tb);
    } else if (auto* cb = dynamic_cast<ComboBox*>(&owner)) {
        peer = std::make_unique<ComboBoxAutomationPeer>(*cb);
    } else if (auto* s = dynamic_cast<Selector*>(&owner)) {
        peer = std::make_unique<SelectorAutomationPeer>(*s);
    } else if (auto* p = dynamic_cast<ProgressBar*>(&owner)) {
        peer = std::make_unique<ProgressBarAutomationPeer>(*p);
    } else if (auto* r = dynamic_cast<RangeBase*>(&owner)) {
        peer = std::make_unique<RangeAutomationPeer>(*r);
    } else if (auto* e = dynamic_cast<Expander*>(&owner)) {
        peer = std::make_unique<ExpandCollapseAutomationPeer>(*e);
    } else if (auto* tv = dynamic_cast<TextVisual*>(&owner)) {
        peer = std::make_unique<TextAutomationPeer>(*tv);
    } else {
        peer = std::make_unique<GenericAutomationPeer>(owner);
    }

    AutomationPeer* raw = peer.get();
    cache.emplace(&owner, std::move(peer));
    return raw;
}

void AutomationPeerFactory::clear(const Visual& owner) {
    peer_cache().erase(&owner);
}

void AutomationPeerFactory::clear_all() {
    peer_cache().clear();
}

} // namespace iui
