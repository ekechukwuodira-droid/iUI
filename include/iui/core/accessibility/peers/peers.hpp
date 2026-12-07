// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <any>
#include <memory>
#include <string>
#include <vector>
#include "iui/core/accessibility/core/accessibility_core.hpp"
#include "iui/core/base/event.hpp"
#include "iui/core/controls/basic/basic.hpp"
#include "iui/core/controls/range/range.hpp"
#include "iui/core/controls/selection/selection.hpp"
#include "iui/core/controls/text/text_box.hpp"
#include "iui/core/visual/visual.hpp"

namespace iui {

class SelectorAutomationPeer : public AutomationPeer {
public:
    explicit SelectorAutomationPeer(Selector& owner);
    std::string name() const override;
    std::vector<AutomationPattern> supported_patterns() const override { return {AutomationPattern::Selection}; }
    std::any get_property(AutomationProperty property) const override;
    void* get_pattern(AutomationPattern pattern) override { return pattern == AutomationPattern::Selection ? this : nullptr; }
    void notify_selection() { raise_automation_event(AutomationEventId::SelectionItemPatternOnElementSelected); }

protected:
    Selector& selector() const { return *selector_; }

private:
    Selector* selector_ = nullptr;
};

class SelectionItemAutomationPeer final : public AutomationPeer {
public:
    SelectionItemAutomationPeer(Selector& selector, int index);
    bool is_selected() const;
    std::string name() const override;
    std::vector<AutomationPattern> supported_patterns() const override { return {AutomationPattern::SelectionItem}; }
    std::any get_property(AutomationProperty property) const override;
    void* get_pattern(AutomationPattern pattern) override { return pattern == AutomationPattern::SelectionItem ? this : nullptr; }
    void select();
    void add_to_selection() { select(); }
    void remove_from_selection();

private:
    Selector* selector_ = nullptr;
    int index_ = -1;
};

class ExpandCollapseAutomationPeer final : public AutomationPeer {
public:
    explicit ExpandCollapseAutomationPeer(Expander& owner);
    std::string name() const override;
    std::vector<AutomationPattern> supported_patterns() const override { return {AutomationPattern::ExpandCollapse}; }
    std::any get_property(AutomationProperty property) const override;
    void* get_pattern(AutomationPattern pattern) override { return pattern == AutomationPattern::ExpandCollapse ? this : nullptr; }
    ExpandCollapseState state() const;
    void expand();
    void collapse();
    void toggle();
    void notify_expanded_changed() { raise_automation_event(AutomationEventId::ExpandCollapseStateChanged); }

private:
    Expander* expander_ = nullptr;
};

class ProgressBarAutomationPeer final : public AutomationPeer {
public:
    explicit ProgressBarAutomationPeer(ProgressBar& owner);
    std::string name() const override { return "Progress"; }
    std::vector<AutomationPattern> supported_patterns() const override { return {AutomationPattern::RangeValue}; }
    std::any get_property(AutomationProperty property) const override;
    void* get_pattern(AutomationPattern pattern) override { return pattern == AutomationPattern::RangeValue ? this : nullptr; }

private:
    ProgressBar* bar_ = nullptr;
};

class TextAutomationPeer final : public AutomationPeer {
public:
    explicit TextAutomationPeer(TextVisual& owner);
    std::string name() const override;
    std::vector<AutomationPattern> supported_patterns() const override { return {AutomationPattern::Text}; }
    std::any get_property(AutomationProperty property) const override;
    void* get_pattern(AutomationPattern pattern) override { return pattern == AutomationPattern::Text ? this : nullptr; }

private:
    TextVisual* visual_ = nullptr;
};

class VirtualizedItemAutomationPeer final : public AutomationPeer {
public:
    explicit VirtualizedItemAutomationPeer(Visual& owner);
    std::vector<AutomationPattern> supported_patterns() const override { return {AutomationPattern::VirtualizedItem}; }
    void* get_pattern(AutomationPattern pattern) override { return pattern == AutomationPattern::VirtualizedItem ? this : nullptr; }
    Event<> realize_requested;
    void realize() { realize_requested.emit(); }
};

class ButtonAutomationPeer final : public AutomationPeer {
public:
    explicit ButtonAutomationPeer(Button& owner);
    std::string name() const override;
    std::vector<AutomationPattern> supported_patterns() const override { return {AutomationPattern::Invoke}; }
    void* get_pattern(AutomationPattern pattern) override { return pattern == AutomationPattern::Invoke ? this : nullptr; }
    void invoke() { button_->perform_click(); }
    void notify_invoke() { raise_automation_event(AutomationEventId::InvokePatternOnInvoked); }

private:
    Button* button_ = nullptr;
};

class ToggleAutomationPeer final : public AutomationPeer {
public:
    explicit ToggleAutomationPeer(ToggleButton& owner);
    std::vector<AutomationPattern> supported_patterns() const override { return {AutomationPattern::Toggle}; }
    std::any get_property(AutomationProperty property) const override;
    void* get_pattern(AutomationPattern pattern) override { return pattern == AutomationPattern::Toggle ? this : nullptr; }
    void toggle() { toggle_->toggle(); }
    void notify_toggle() { raise_automation_event(AutomationEventId::ToggleStateChanged); }

private:
    ToggleButton* toggle_ = nullptr;
};

class TextBoxAutomationPeer final : public AutomationPeer {
public:
    explicit TextBoxAutomationPeer(TextBox& owner);
    std::vector<AutomationPattern> supported_patterns() const override {
        return {AutomationPattern::Value, AutomationPattern::Text};
    }
    std::any get_property(AutomationProperty property) const override;
    void* get_pattern(AutomationPattern pattern) override {
        return (pattern == AutomationPattern::Value || pattern == AutomationPattern::Text) ? this : nullptr;
    }
    void set_value(std::string value);
    void notify_text_changed() { raise_automation_event(AutomationEventId::TextChanged); }

private:
    TextBox* text_box_ = nullptr;
};

class RangeAutomationPeer final : public AutomationPeer {
public:
    explicit RangeAutomationPeer(RangeBase& owner);
    std::vector<AutomationPattern> supported_patterns() const override { return {AutomationPattern::RangeValue}; }
    std::any get_property(AutomationProperty property) const override;
    void* get_pattern(AutomationPattern pattern) override { return pattern == AutomationPattern::RangeValue ? this : nullptr; }
    void set_value(double v) { range_->set_value(v); }
    void notify_value_changed() { raise_automation_event(AutomationEventId::ValueChanged); }

private:
    RangeBase* range_ = nullptr;
};

class ComboBoxAutomationPeer final : public SelectorAutomationPeer {
public:
    explicit ComboBoxAutomationPeer(ComboBox& owner);
    AutomationControlType control_type() const override { return AutomationControlType::ComboBox; }
    void open() { combo_->open(); }
    void close() { combo_->close(); }
    void notify_selection() { raise_automation_event(AutomationEventId::SelectionItemPatternOnElementSelected); }

private:
    ComboBox* combo_ = nullptr;
};

class ToggleSwitchAutomationPeer final : public AutomationPeer {
public:
    explicit ToggleSwitchAutomationPeer(ToggleSwitch& owner);
    std::string name() const override;
    std::vector<AutomationPattern> supported_patterns() const override { return {AutomationPattern::Toggle}; }
    std::any get_property(AutomationProperty property) const override;
    void* get_pattern(AutomationPattern pattern) override { return pattern == AutomationPattern::Toggle ? this : nullptr; }
    void toggle() { sw_->toggle(); }

private:
    ToggleSwitch* sw_ = nullptr;
};

class RatingAutomationPeer final : public AutomationPeer {
public:
    explicit RatingAutomationPeer(RatingControl& owner);
    std::vector<AutomationPattern> supported_patterns() const override { return {AutomationPattern::RangeValue}; }
    std::any get_property(AutomationProperty property) const override;
    void* get_pattern(AutomationPattern pattern) override { return pattern == AutomationPattern::RangeValue ? this : nullptr; }
    void set_value(double value);

private:
    RatingControl* rating_ = nullptr;
};

class GenericAutomationPeer final : public AutomationPeer {
public:
    explicit GenericAutomationPeer(Visual& owner);
    std::string name() const override;
};

/// Caches and resolves the appropriate AutomationPeer for any Visual control type.
class AutomationPeerFactory {
public:
    static AutomationPeer* get_peer(Visual& owner);
    static void clear(const Visual& owner);
    static void clear_all();
};

} // namespace iui
