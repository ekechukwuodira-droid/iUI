// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/publishing/accessibility/document_accessibility.hpp"

namespace iui::publishing {

void DocumentAccessibility::describe_document(Visual& visual, std::string name, std::string help) {
    AutomationProperties::set_name(visual, std::move(name));
    AutomationProperties::set_help_text(visual, std::move(help));
    AutomationProperties::set_automation_id(visual, "document-surface");
}

void DocumentAccessibility::describe_page(Visual& visual, int page_number, bool realized) {
    AutomationProperties::set_name(visual, "Page " + std::to_string(page_number));
    AutomationProperties::set_help_text(visual, realized ? "Document page" : "Virtualized document page");
    AutomationProperties::set_automation_id(visual, "document-page-" + std::to_string(page_number));
}

} // namespace iui::publishing
