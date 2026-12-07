// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// The Windows implementations of the optional platform services (internal; reach them through Win32Platform).
#pragma once
#include <windows.h>
#include <memory>
#include <string>
#include <unordered_map>
#include "iui/core/services/clipboard.hpp"
#include "iui/core/platform/platform.hpp"

namespace iui::win32 {

/// The system clipboard; falls back to an in-process copy while the system clipboard is busy.
class Win32Clipboard final : public IClipboardBackend {
public:
    void set_content(const std::optional<std::string>& text, const std::map<std::string, std::vector<std::uint8_t>>* formats) override;
    std::string get_text() override;
    bool contains(const std::string& format) override;
    std::optional<std::vector<std::uint8_t>> get_data(const std::string& format) override;
    std::optional<std::vector<std::uint8_t>> get_dib() override;
    std::vector<std::string> get_files() override;
private:
    InMemoryClipboard fallback_;
};

class Win32FileDialogs final : public IFileDialogService {
public:
    void set_owner(std::intptr_t owner) override { owner_ = reinterpret_cast<HWND>(owner); }
    std::optional<std::string> open_file(const std::vector<FileFilter>&, const std::string& title) override;
    std::optional<std::string> save_file(const std::string& suggested, const std::vector<FileFilter>&, const std::string& default_ext, const std::string& title) override;
    std::vector<std::string> open_files(const std::vector<FileFilter>&, const std::string& title) override;
private:
    HWND owner_ = nullptr;
};

class Win32Messages final : public IMessageService {
public:
    MessageResult show(std::intptr_t owner, const std::string& caption, const std::string& text, MessageButtons, MessageIcon) override;
};

class Win32Screens final : public IScreenService {
public:
    PixelRect work_area_for(std::intptr_t owner, const std::optional<PixelRect>& near_rect) override;
    bool is_on_any_monitor(const PixelRect& r) override;
};

class Win32Cursors final : public ICursorHandleProvider {
public:
    std::intptr_t create_handle(StandardCursor cursor) override;
    void destroy_handle(std::intptr_t) override {}          // system cursors are shared; nothing to free
};

/// Installed families through GDI font enumeration (sorted, without vertical "@" variants).
class Win32Fonts final : public IFontCatalog {
public:
    std::string source() const override { return "GDI"; }
    std::vector<std::string> families() override;
};

/// Text metrics from the native DirectWrite exports, so layout matches what the renderer draws.
class DirectWriteTextMeasurer final : public ITextMeasurer {
public:
    /// Null when iUI.Native.dll or its text exports are unavailable.
    static std::shared_ptr<DirectWriteTextMeasurer> try_create();
    std::string name() const override { return "directwrite"; }
    float width(std::string_view utf8, const TextStyle& style) const override;
    FontMetrics metrics(const TextStyle& style) const override;
private:
    mutable std::unordered_map<std::string, float> width_cache_;
    mutable std::unordered_map<std::string, FontMetrics> metrics_cache_;
    EstimatedTextMeasurer fallback_;
};

} // namespace iui::win32
