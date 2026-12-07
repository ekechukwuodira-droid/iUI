// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/platform/platform.hpp"
#include "iui/core/services/clipboard.hpp"
#include "iui/core/text/text.hpp"

namespace iui {

namespace {
std::shared_ptr<IPlatform> g_platform;
int g_version = 0;

struct HeadlessScreens final : IScreenService {
    PixelRect work_area_for(std::intptr_t, const std::optional<PixelRect>&) override { return {0, 0, 1920, 1040}; }
    bool is_on_any_monitor(const PixelRect&) override { return true; }
};
/// Answers the safe way: nothing is saved, confirmed or lost silently.
struct HeadlessMessages final : IMessageService {
    MessageResult show(std::intptr_t, const std::string&, const std::string&, MessageButtons b, MessageIcon) override {
        return b == MessageButtons::YesNoCancel ? MessageResult::Cancel : b == MessageButtons::YesNo ? MessageResult::No : MessageResult::Ok;
    }
};
struct HeadlessFileDialogs final : IFileDialogService {
    void set_owner(std::intptr_t) override {}
    std::optional<std::string> open_file(const std::vector<FileFilter>&, const std::string&) override { return std::nullopt; }
    std::optional<std::string> save_file(const std::string&, const std::vector<FileFilter>&, const std::string&, const std::string&) override { return std::nullopt; }
    std::vector<std::string> open_files(const std::vector<FileFilter>&, const std::string&) override { return {}; }
};
} // namespace

void PlatformServices::register_platform(std::shared_ptr<IPlatform> p) {
    g_platform = std::move(p);
    ++g_version;
    Clipboard::on_platform_changed();
    TextMeasurement::on_platform_changed();
}
void PlatformServices::unregister() {
    g_platform.reset();
    ++g_version;
    Clipboard::on_platform_changed();
    TextMeasurement::on_platform_changed();
}
IPlatform* PlatformServices::current() { return g_platform.get(); }
int PlatformServices::version() { return g_version; }
IScreenService& PlatformServices::screens() {
    static HeadlessScreens h;
    auto* s = g_platform ? g_platform->screens() : nullptr;
    return s ? *s : h;
}
IMessageService& PlatformServices::messages() {
    static HeadlessMessages h;
    auto* s = g_platform ? g_platform->messages() : nullptr;
    return s ? *s : h;
}
IFileDialogService& PlatformServices::file_dialogs() {
    static HeadlessFileDialogs h;
    auto* s = g_platform ? g_platform->file_dialogs() : nullptr;
    return s ? *s : h;
}
ICursorHandleProvider* PlatformServices::cursors() { return g_platform ? g_platform->cursors() : nullptr; }
IFontCatalog* PlatformServices::fonts() { return g_platform ? g_platform->fonts() : nullptr; }
ITextOutlineProvider* PlatformServices::text_outlines() { return g_platform ? g_platform->text_outlines() : nullptr; }
ISystemSpellChecker* PlatformServices::system_spelling() { return g_platform ? g_platform->system_spelling() : nullptr; }

std::vector<FileFilter> FileFilter::parse(std::string_view legacy) {
    std::vector<FileFilter> result;
    if (legacy.empty()) { result.push_back(all_files()); return result; }
    std::vector<std::string> parts;
    std::size_t pos = 0;
    while (pos < legacy.size()) {
        std::size_t nul = legacy.find('\0', pos);
        if (nul == std::string_view::npos) {
            if (pos < legacy.size()) parts.emplace_back(legacy.substr(pos));
            break;
        }
        if (nul > pos) parts.emplace_back(legacy.substr(pos, nul - pos));
        pos = nul + 1;
    }
    for (std::size_t i = 0; i + 1 < parts.size(); i += 2) {
        result.push_back({parts[i], parts[i + 1]});
    }
    if (result.empty()) result.push_back(all_files());
    return result;
}

} // namespace iui
