// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <optional>
#include <string>
#include <string_view>
#include "iui/core/window/window.hpp"

namespace iui::publishing {

/// Open/save helpers for the iSuite document types (.docx, .rtf, .txt, .idoc).
class DocumentFileDialogs {
public:
    static std::string_view document_filter() {
        static constexpr char kFilter[] = "Documents\0*.docx;*.rtf;*.txt;*.idoc\0All Files\0*.*\0";
        return std::string_view(kFilter, sizeof(kFilter) - 1);
    }

    static std::optional<std::string> open_file(const FileDialogService& dialogs) {
        return dialogs.open_file(document_filter());
    }

    static std::optional<std::string> save_file(const FileDialogService& dialogs, const std::string& suggested_name) {
        return dialogs.save_file(suggested_name, document_filter(), "");
    }
};

} // namespace iui::publishing
