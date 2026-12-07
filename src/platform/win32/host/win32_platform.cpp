// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/platform/win32/host/win32_platform.hpp"
#include "iui/platform/win32/host/spell_checker/windows_spell_checker.hpp"
#include "iui/platform/win32/host/text_outlines/directwrite_outline_provider.hpp"
#include "iui/platform/win32/host/win32_window_host.hpp"
#include "win32_services.hpp"

namespace iui::win32 {

Win32Platform::Win32Platform()
    : clipboard_(std::make_unique<Win32Clipboard>()), dialogs_(std::make_unique<Win32FileDialogs>()), messages_(std::make_unique<Win32Messages>()),
      screens_(std::make_unique<Win32Screens>()), cursors_(std::make_unique<Win32Cursors>()), fonts_(std::make_unique<Win32Fonts>()),
      outlines_(std::make_unique<DirectWriteOutlineProvider>()), spelling_(std::make_unique<WindowsSpellChecker>()) {}
Win32Platform::~Win32Platform() = default;

std::shared_ptr<Win32Platform> Win32Platform::use() {
    Win32WindowHost::ensure_dpi_awareness();
    auto platform = std::make_shared<Win32Platform>();
    PlatformServices::register_platform(platform);
    return platform;
}

void Win32Platform::set_icon_file(std::wstring path) { Win32WindowHost::icon_file = std::move(path); }

std::unique_ptr<IWindowHost> Win32Platform::create_window_host(Window&) { return std::make_unique<Win32WindowHost>(); }
IClipboardBackend* Win32Platform::clipboard() { return clipboard_.get(); }
IFileDialogService* Win32Platform::file_dialogs() { return dialogs_.get(); }
IMessageService* Win32Platform::messages() { return messages_.get(); }
IScreenService* Win32Platform::screens() { return screens_.get(); }
ICursorHandleProvider* Win32Platform::cursors() { return cursors_.get(); }
IFontCatalog* Win32Platform::fonts() { return fonts_.get(); }
ITextOutlineProvider* Win32Platform::text_outlines() { return outlines_.get(); }
ISystemSpellChecker* Win32Platform::system_spelling() { return spelling_.get(); }

std::shared_ptr<ITextMeasurer> Win32Platform::text_measurer() {
    if (!measurer_tried_) { measurer_tried_ = true; measurer_ = DirectWriteTextMeasurer::try_create(); }   // null: estimates stand in
    return measurer_;
}

} // namespace iui::win32
