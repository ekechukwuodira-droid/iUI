// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
#include "iui/core/platform/platform.hpp"

struct ISpellChecker;
struct ISpellCheckerFactory;

namespace iui::win32 {

/// Windows spell checking API (ISpellChecker COM, Windows 8+) behind ISystemSpellChecker.
class WindowsSpellChecker final : public ISystemSpellChecker {
public:
    WindowsSpellChecker() = default;
    ~WindowsSpellChecker() override;

    bool is_available(const std::string& language_tag) override;
    std::vector<std::pair<int, int>> check(const std::string& language_tag, const std::string& utf8) override;
    std::vector<std::string> suggest(const std::string& language_tag, const std::string& word, int max) override;

private:
    ISpellChecker* checker_for(const std::string& tag);

    std::mutex mutex_;
    ISpellCheckerFactory* factory_ = nullptr;
    bool factory_tried_ = false;
    std::unordered_map<std::string, ISpellChecker*> checkers_;
};

} // namespace iui::win32
