// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <any>
#include <cstdint>
#include <string>
#include <vector>
#include "iui/core/base/event.hpp"
#include "iui/core/property/property.hpp"

namespace iui {

class Visual;

enum class AutomationControlType {
    Custom, Button, CheckBox, ComboBox, Edit, List, ListItem, ProgressBar, Text, Window, Document, Group
};

enum class AutomationPattern {
    Invoke, Selection, SelectionItem, ExpandCollapse, RangeValue, Text, Value, Toggle, VirtualizedItem
};

enum class AutomationProperty {
    IsSelected, Value, IsExpanded, RangeValue, RangeMinimum, RangeMaximum, HelpText, AutomationId, Name, IsEnabled, ControlType
};

enum class ExpandCollapseState { Expanded, Collapsed };

enum class AutomationEventId {
    AutomationFocusChanged, InvokePatternOnInvoked, SelectionItemPatternOnElementSelected,
    ExpandCollapseStateChanged, ToggleStateChanged, ValueChanged, TextChanged, StructureChanged
};

/// Attached accessibility properties on any Visual.
class AutomationProperties {
public:
    static const TypedProperty<std::string>& automation_id_property();
    static const TypedProperty<std::string>& help_text_property();
    static const TypedProperty<std::string>& name_property();

    static std::string get_automation_id(const Visual& v);
    static void set_automation_id(Visual& v, std::string value);
    static std::string get_help_text(const Visual& v);
    static void set_help_text(Visual& v, std::string value);
    static std::string get_name(const Visual& v);
    static void set_name(Visual& v, std::string value);
};

/// Base class for UI automation peers attached to Visuals.
class AutomationPeer {
public:
    AutomationPeer(Visual& owner, AutomationControlType type) : owner_(&owner), control_type_(type) {}
    virtual ~AutomationPeer() = default;

    Visual& owner() const { return *owner_; }
    virtual AutomationControlType control_type() const { return control_type_; }
    virtual std::string name() const;
    virtual std::vector<AutomationPattern> supported_patterns() const { return {}; }
    virtual std::any get_property(AutomationProperty prop) const;
    virtual void* get_pattern(AutomationPattern) { return nullptr; }

    Event<AutomationEventId> automation_event;
    void notify(AutomationEventId id) { raise_automation_event(id); }
    std::uintptr_t runtime_id() const { return reinterpret_cast<std::uintptr_t>(owner_); }

protected:
    void raise_automation_event(AutomationEventId id) { automation_event.emit(id); }

private:
    Visual* owner_ = nullptr;
    AutomationControlType control_type_ = AutomationControlType::Custom;
};

inline std::uintptr_t stable_runtime_id(const Visual& v) {
    return reinterpret_cast<std::uintptr_t>(&v);
}

} // namespace iui
