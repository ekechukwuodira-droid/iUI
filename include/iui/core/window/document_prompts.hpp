// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <cstdint>
#include <exception>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "iui/core/platform/platform.hpp"

namespace iui {

class Window;

/// The answer to DocumentPrompts::ask_to_save.
enum class SaveChoice { Save, DontSave, Cancel };

struct WindowExceptionEventArgs {
    std::uint32_t message = 0;
    std::exception_ptr exception;
    std::string what;
};

struct WindowFrameEventArgs {
    int change = 0;
};

/// Modal prompts that protect the user's work. Headless defaults never lose work silently.
class DocumentPrompts {
public:
    static SaveChoice ask_to_save(const Window& owner, const std::string& app_name, const std::string& document_name);
    static bool confirm(const Window& owner, const std::string& app_name, const std::string& text);
    static void show_error(const Window& owner, const std::string& app_name, const std::string& text);
};

/// Open/save dialogs for apps backed by PlatformServices::file_dialogs().
class FileDialogService {
public:
    std::intptr_t owner = 0;

    std::optional<std::string> open_file(std::string_view legacy_filter, const std::string& title = {}) const;
    std::optional<std::string> save_file(const std::string& suggested_name, std::string_view legacy_filter,
                                         const std::string& default_ext, const std::string& title = {}) const;
    std::vector<std::string> open_files(std::string_view legacy_filter, const std::string& title = {}) const;
};

} // namespace iui
