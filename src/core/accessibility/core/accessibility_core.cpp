// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/accessibility/core/accessibility_core.hpp"
#include "iui/core/visual/visual.hpp"

namespace iui {

const TypedProperty<std::string>& AutomationProperties::automation_id_property() {
    static const auto p = TypedProperty<std::string>::register_attached("AutomationId", "AutomationProperties", std::string{});
    return p;
}

const TypedProperty<std::string>& AutomationProperties::help_text_property() {
    static const auto p = TypedProperty<std::string>::register_attached("HelpText", "AutomationProperties", std::string{});
    return p;
}

const TypedProperty<std::string>& AutomationProperties::name_property() {
    static const auto p = TypedProperty<std::string>::register_attached("Name", "AutomationProperties", std::string{});
    return p;
}

std::string AutomationProperties::get_automation_id(const Visual& v) { return v.get_value(automation_id_property()); }
void AutomationProperties::set_automation_id(Visual& v, std::string value) { v.set_value(automation_id_property(), std::move(value)); }
std::string AutomationProperties::get_help_text(const Visual& v) { return v.get_value(help_text_property()); }
void AutomationProperties::set_help_text(Visual& v, std::string value) { v.set_value(help_text_property(), std::move(value)); }
std::string AutomationProperties::get_name(const Visual& v) { return v.get_value(name_property()); }
void AutomationProperties::set_name(Visual& v, std::string value) { v.set_value(name_property(), std::move(value)); }

std::string AutomationPeer::name() const { return AutomationProperties::get_name(*owner_); }

std::any AutomationPeer::get_property(AutomationProperty prop) const {
    switch (prop) {
        case AutomationProperty::Name: return name();
        case AutomationProperty::ControlType: return control_type();
        case AutomationProperty::IsEnabled: return owner_->enabled();
        case AutomationProperty::AutomationId: return AutomationProperties::get_automation_id(*owner_);
        case AutomationProperty::HelpText: return AutomationProperties::get_help_text(*owner_);
        default: return {};
    }
}

} // namespace iui
