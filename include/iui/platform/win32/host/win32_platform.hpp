// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// The Windows platform connector (Windows-only): Win32 windows, Direct2D rendering through iUI.Native.dll, DirectWrite
// text metrics, the system clipboard, file dialogs, message boxes, cursors, installed fonts and monitor queries.
//
//   int main() { iui::win32::Win32Platform::use();  iui::Window w("Hello", 900, 600);  return iui::Application::run(w); }
#pragma once
#include <memory>
#include <string>
#include "iui/core/platform/platform.hpp"

namespace iui::win32 {

class Win32Clipboard; class Win32FileDialogs; class Win32Messages; class Win32Screens; class Win32Cursors; class Win32Fonts;
class WindowsSpellChecker; class DirectWriteOutlineProvider;

class Win32Platform final : public IPlatform {
public:
    Win32Platform();
    ~Win32Platform() override;

    /// Registers the connector (and opts the process into per-monitor DPI awareness). Call once, before the first window.
    static std::shared_ptr<Win32Platform> use();
    /// Icon file (.ico) for title bars and taskbar buttons. Set before the first window is created.
    static void set_icon_file(std::wstring path);

    std::string name() const override { return "Win32"; }
    std::unique_ptr<IWindowHost> create_window_host(Window& window) override;
    IClipboardBackend* clipboard() override;
    IFileDialogService* file_dialogs() override;
    IMessageService* messages() override;
    IScreenService* screens() override;
    ICursorHandleProvider* cursors() override;
    std::shared_ptr<ITextMeasurer> text_measurer() override;
    IFontCatalog* fonts() override;
    ITextOutlineProvider* text_outlines() override;
    ISystemSpellChecker* system_spelling() override;

private:
    std::unique_ptr<Win32Clipboard> clipboard_;
    std::unique_ptr<Win32FileDialogs> dialogs_;
    std::unique_ptr<Win32Messages> messages_;
    std::unique_ptr<Win32Screens> screens_;
    std::unique_ptr<Win32Cursors> cursors_;
    std::unique_ptr<Win32Fonts> fonts_;
    std::unique_ptr<DirectWriteOutlineProvider> outlines_;
    std::unique_ptr<WindowsSpellChecker> spelling_;
    std::shared_ptr<ITextMeasurer> measurer_;
    bool measurer_tried_ = false;
};

} // namespace iui::win32
