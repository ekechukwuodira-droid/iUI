// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <map>
#include <mutex>
#include <string>
#include "iui/core/platform/platform.hpp"

namespace iui {

/// In-process clipboard: the headless default and a fallback for connectors when the system clipboard is busy.
class InMemoryClipboard final : public IClipboardBackend {
public:
    void set_content(const std::optional<std::string>& text, const std::map<std::string, std::vector<std::uint8_t>>* formats) override;
    std::string get_text() override;
    bool contains(const std::string& format) override;
    std::optional<std::vector<std::uint8_t>> get_data(const std::string& format) override;
    std::optional<std::vector<std::uint8_t>> get_dib() override;
    std::vector<std::string> get_files() override;
    void set_files(std::vector<std::string> files);
private:
    std::mutex mutex_;
    std::string text_;
    std::map<std::string, std::vector<std::uint8_t>> formats_;
    std::vector<std::string> files_;
};

/// The system clipboard facade apps call; backed by the registered platform (in-process store otherwise).
class Clipboard {
public:
    static constexpr const char* kPng = "PNG";
    static constexpr const char* kSvg = "image/svg+xml";
    static IClipboardBackend& backend();
    static void on_platform_changed();
    static void set_text(const std::string& t) { set_content(t, nullptr); }
    static std::string get_text() { return backend().get_text(); }
    static void set_content(const std::optional<std::string>& text, const std::map<std::string, std::vector<std::uint8_t>>* formats) { backend().set_content(text, formats); }
    static bool contains(const std::string& f) { return backend().contains(f); }
    static std::optional<std::vector<std::uint8_t>> get_data(const std::string& f) { return backend().get_data(f); }
    static std::vector<std::string> get_files() { return backend().get_files(); }
    /// Test hook: puts files on the stand-in clipboard (headless only).
    static void set_fallback_files(std::vector<std::string> files);
};

} // namespace iui
