// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <string>
#include "iui/core/accessibility/peers/peers.hpp"
#include "iui/core/visual/visual.hpp"

namespace iui::publishing {

/// Semantic accessibility helpers for document and page hosts (independent of the document engine).
class DocumentAccessibility {
public:
    static void describe_document(Visual& visual, std::string name, std::string help = "Editable document");
    static void describe_page(Visual& visual, int page_number, bool realized);
};

} // namespace iui::publishing
