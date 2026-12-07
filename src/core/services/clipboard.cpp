// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/services/clipboard.hpp"

namespace iui {

void InMemoryClipboard::set_content(const std::optional<std::string>& text, const std::map<std::string, std::vector<std::uint8_t>>* formats) {
    std::lock_guard<std::mutex> l(mutex_);
    text_ = text.value_or("");
    files_.clear();
    formats_.clear();
    if (formats) formats_ = *formats;
}
std::string InMemoryClipboard::get_text() { std::lock_guard<std::mutex> l(mutex_); return text_; }
bool InMemoryClipboard::contains(const std::string& f) {
    std::lock_guard<std::mutex> l(mutex_);
    if (f == "Text") return !text_.empty();
    if (f == "Files") return !files_.empty();
    return formats_.count(f) > 0;
}
std::optional<std::vector<std::uint8_t>> InMemoryClipboard::get_data(const std::string& f) {
    std::lock_guard<std::mutex> l(mutex_);
    auto it = formats_.find(f);
    return it == formats_.end() ? std::nullopt : std::optional<std::vector<std::uint8_t>>(it->second);
}
std::optional<std::vector<std::uint8_t>> InMemoryClipboard::get_dib() { return get_data("DIB"); }
std::vector<std::string> InMemoryClipboard::get_files() { std::lock_guard<std::mutex> l(mutex_); return files_; }
void InMemoryClipboard::set_files(std::vector<std::string> files) {
    std::lock_guard<std::mutex> l(mutex_);
    files_ = std::move(files); text_.clear(); formats_.clear();
}

namespace {
InMemoryClipboard& headless() { static InMemoryClipboard c; return c; }
IClipboardBackend* g_backend = nullptr;
}
IClipboardBackend& Clipboard::backend() { return g_backend ? *g_backend : headless(); }
void Clipboard::on_platform_changed() { auto* p = PlatformServices::current(); g_backend = p ? p->clipboard() : nullptr; }
void Clipboard::set_fallback_files(std::vector<std::string> files) { headless().set_files(std::move(files)); }

} // namespace iui
