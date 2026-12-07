// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "win32_services.hpp"
#include <algorithm>
#include <set>
#include <shellapi.h>
#include <commdlg.h>
#include "win32_util.hpp"

namespace iui::win32 {

// ------------------------------------------------------------------------------------------------ clipboard
namespace {
/// Opens the clipboard, retrying briefly: another program may hold it for a moment.
struct ClipboardScope {
    bool open = false;
    explicit ClipboardScope(HWND owner = nullptr) {
        for (int i = 0; i < 8 && !open; ++i) { open = OpenClipboard(owner) != FALSE; if (!open) Sleep(10); }
    }
    ~ClipboardScope() { if (open) CloseClipboard(); }
};

HGLOBAL make_global(const void* data, std::size_t bytes) {
    if (!data || bytes == 0) return nullptr;
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!h) return nullptr;
    void* p = GlobalLock(h);
    if (!p) {
        GlobalFree(h);
        return nullptr;
    }
    std::memcpy(p, data, bytes);
    GlobalUnlock(h);
    return h;
}

std::optional<std::vector<std::uint8_t>> read_global(HANDLE h) {
    if (!h) return std::nullopt;
    const SIZE_T size = GlobalSize(h);
    const void* p = GlobalLock(h);
    if (!p) return std::nullopt;
    std::vector<std::uint8_t> out(static_cast<const std::uint8_t*>(p), static_cast<const std::uint8_t*>(p) + size);
    GlobalUnlock(h);
    return out;
}

UINT format_id(const std::string& name) { return RegisterClipboardFormatW(to_wide(name).c_str()); }
} // namespace

void Win32Clipboard::set_content(const std::optional<std::string>& text, const std::map<std::string, std::vector<std::uint8_t>>* formats) {
    fallback_.set_content(text, formats);                       // keep an in-process copy in case the system clipboard is busy
    ClipboardScope scope;
    if (!scope.open) return;
    EmptyClipboard();
    if (text && !text->empty()) {
        const std::wstring w = to_wide(*text);
        if (HGLOBAL h = make_global(w.c_str(), (w.size() + 1) * sizeof(wchar_t))) {
            if (!SetClipboardData(CF_UNICODETEXT, h)) GlobalFree(h);
        }
    }
    if (formats) {
        for (const auto& [name, bytes] : *formats) {
            if (bytes.empty()) continue;
            if (HGLOBAL h = make_global(bytes.data(), bytes.size())) {
                if (!SetClipboardData(format_id(name), h)) GlobalFree(h);
            }
        }
    }
}

std::string Win32Clipboard::get_text() {
    ClipboardScope scope;
    if (!scope.open) return fallback_.get_text();
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT)) return {};
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    if (!h) return {};
    const wchar_t* p = static_cast<const wchar_t*>(GlobalLock(h));
    if (!p) return {};
    std::string s = to_utf8(p);
    GlobalUnlock(h);
    return s;
}

bool Win32Clipboard::contains(const std::string& format) {
    ClipboardScope scope;
    if (!scope.open) return fallback_.contains(format);
    if (format == "Text") return IsClipboardFormatAvailable(CF_UNICODETEXT) != FALSE;
    if (format == "Files") return IsClipboardFormatAvailable(CF_HDROP) != FALSE;
    if (format == "Bitmap") return IsClipboardFormatAvailable(CF_DIBV5) || IsClipboardFormatAvailable(CF_DIB) || IsClipboardFormatAvailable(CF_BITMAP);
    return IsClipboardFormatAvailable(format_id(format)) != FALSE;
}

std::optional<std::vector<std::uint8_t>> Win32Clipboard::get_data(const std::string& format) {
    ClipboardScope scope;
    if (!scope.open) return fallback_.get_data(format);
    const UINT id = format_id(format);
    return IsClipboardFormatAvailable(id) ? read_global(GetClipboardData(id)) : std::nullopt;
}

std::optional<std::vector<std::uint8_t>> Win32Clipboard::get_dib() {
    ClipboardScope scope;
    if (!scope.open) return fallback_.get_dib();
    for (UINT f : {static_cast<UINT>(CF_DIBV5), static_cast<UINT>(CF_DIB)})
        if (IsClipboardFormatAvailable(f)) return read_global(GetClipboardData(f));
    return std::nullopt;
}

std::vector<std::string> Win32Clipboard::get_files() {
    ClipboardScope scope;
    if (!scope.open) return fallback_.get_files();
    std::vector<std::string> files;
    if (!IsClipboardFormatAvailable(CF_HDROP)) return files;
    HDROP drop = static_cast<HDROP>(GetClipboardData(CF_HDROP));
    if (!drop) return files;
    const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
    for (UINT i = 0; i < count; ++i) {
        const UINT len = DragQueryFileW(drop, i, nullptr, 0);
        std::wstring path(len, L'\0');
        DragQueryFileW(drop, i, path.data(), len + 1);
        files.push_back(to_utf8(path));
    }
    return files;
}

// ------------------------------------------------------------------------------------------------ file dialogs
namespace {
std::wstring native_filter(const std::vector<FileFilter>& filters) {
    std::wstring out;
    const std::vector<FileFilter> fallback{{"All Files", "*.*"}};
    for (const FileFilter& f : (filters.empty() ? fallback : filters)) {
        out += to_wide(f.name); out.push_back(L'\0');
        out += to_wide(f.patterns); out.push_back(L'\0');
    }
    out.push_back(L'\0');
    return out;
}

/// Runs a common dialog. Returns the raw buffer contents on success (up to the double NUL), empty on cancel.
std::vector<std::wstring> run_dialog(HWND owner, bool save, bool multi, const std::string& suggested, const std::vector<FileFilter>& filters,
                                     const std::string& default_ext, const std::string& title) {
    std::vector<wchar_t> buffer(32768, L'\0');
    const std::wstring name = to_wide(suggested);
    std::copy_n(name.begin(), std::min(name.size(), buffer.size() - 1), buffer.begin());
    const std::wstring filter = native_filter(filters), wtitle = to_wide(title), ext = to_wide(default_ext);
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof ofn;
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = filter.c_str();
    ofn.nFilterIndex = 1;
    ofn.lpstrFile = buffer.data();
    ofn.nMaxFile = static_cast<DWORD>(buffer.size());
    ofn.lpstrTitle = wtitle.empty() ? nullptr : wtitle.c_str();
    ofn.lpstrDefExt = ext.empty() ? nullptr : ext.c_str();
    ofn.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST) | (multi ? OFN_ALLOWMULTISELECT : 0);
    if (!(save ? GetSaveFileNameW(&ofn) : GetOpenFileNameW(&ofn))) return {};
    std::vector<std::wstring> parts;
    for (const wchar_t* p = buffer.data(); *p; p += wcslen(p) + 1) parts.emplace_back(p);
    return parts;
}
} // namespace

std::optional<std::string> Win32FileDialogs::open_file(const std::vector<FileFilter>& f, const std::string& title) {
    auto r = run_dialog(owner_, false, false, "", f, "", title);
    return r.empty() ? std::nullopt : std::optional<std::string>(to_utf8(r[0]));
}
std::optional<std::string> Win32FileDialogs::save_file(const std::string& suggested, const std::vector<FileFilter>& f, const std::string& ext, const std::string& title) {
    auto r = run_dialog(owner_, true, false, suggested, f, ext, title);
    return r.empty() ? std::nullopt : std::optional<std::string>(to_utf8(r[0]));
}
std::vector<std::string> Win32FileDialogs::open_files(const std::vector<FileFilter>& f, const std::string& title) {
    const auto parts = run_dialog(owner_, false, true, "", f, "", title);
    std::vector<std::string> out;
    if (parts.size() == 1) out.push_back(to_utf8(parts[0]));                       // a single selection comes back as one full path
    else if (parts.size() > 1)                                                       // otherwise: directory, then file names
        for (std::size_t i = 1; i < parts.size(); ++i) out.push_back(to_utf8(parts[0] + L"\\" + parts[i]));
    return out;
}

// ------------------------------------------------------------------------------------------------ messages, screens, cursors
MessageResult Win32Messages::show(std::intptr_t owner, const std::string& caption, const std::string& text, MessageButtons buttons, MessageIcon icon) {
    UINT type = buttons == MessageButtons::YesNoCancel ? MB_YESNOCANCEL : buttons == MessageButtons::YesNo ? MB_YESNO : MB_OK;
    type |= icon == MessageIcon::Warning ? MB_ICONWARNING : icon == MessageIcon::Error ? MB_ICONERROR : 0;
    switch (MessageBoxW(reinterpret_cast<HWND>(owner), to_wide(text).c_str(), to_wide(caption).c_str(), type)) {
        case IDYES: return MessageResult::Yes;
        case IDNO: return MessageResult::No;
        case IDCANCEL: return MessageResult::Cancel;
        default: return buttons == MessageButtons::Ok ? MessageResult::Ok : MessageResult::Cancel;
    }
}

PixelRect Win32Screens::work_area_for(std::intptr_t owner, const std::optional<PixelRect>& near_rect) {
    HMONITOR mon = nullptr;
    if (near_rect) {
        RECT r{near_rect->left, near_rect->top, near_rect->right, near_rect->bottom};
        mon = MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST);
    } else if (owner) {
        mon = MonitorFromWindow(reinterpret_cast<HWND>(owner), MONITOR_DEFAULTTONEAREST);
    } else {
        mon = MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
    }
    MONITORINFO mi{};
    mi.cbSize = sizeof mi;
    if (mon && GetMonitorInfoW(mon, &mi)) return {static_cast<int>(mi.rcWork.left), static_cast<int>(mi.rcWork.top), static_cast<int>(mi.rcWork.right), static_cast<int>(mi.rcWork.bottom)};
    return {0, 0, 1920, 1040};
}

bool Win32Screens::is_on_any_monitor(const PixelRect& r) {
    RECT rc{r.left, r.top, r.right, r.bottom};
    return MonitorFromRect(&rc, MONITOR_DEFAULTTONULL) != nullptr;
}

std::intptr_t Win32Cursors::create_handle(StandardCursor cursor) {
    return reinterpret_cast<std::intptr_t>(LoadCursorW(nullptr, MAKEINTRESOURCEW(static_cast<int>(cursor))));
}

// ------------------------------------------------------------------------------------------------ fonts
namespace {
int CALLBACK collect_family(const LOGFONTW* lf, const TEXTMETRICW*, DWORD, LPARAM param) {
    auto* names = reinterpret_cast<std::set<std::string>*>(param);
    const std::wstring face = lf->lfFaceName;
    if (!face.empty() && face[0] != L'@') names->insert(to_utf8(face));     // '@' marks vertical variants
    return 1;
}
} // namespace

std::vector<std::string> Win32Fonts::families() {
    std::set<std::string> names;
    if (HDC dc = GetDC(nullptr)) {
        LOGFONTW lf{};
        lf.lfCharSet = DEFAULT_CHARSET;
        EnumFontFamiliesExW(dc, &lf, collect_family, reinterpret_cast<LPARAM>(&names), 0);
        ReleaseDC(nullptr, dc);
    }
    return {names.begin(), names.end()};
}

// ------------------------------------------------------------------------------------------------ DirectWrite text metrics
namespace {
using MeasureFn = HRESULT(__stdcall*)(const wchar_t*, float, UINT32, int, const wchar_t*, UINT32, const wchar_t*, const wchar_t*, int, float*);
using MetricsFn = HRESULT(__stdcall*)(const wchar_t*, float, UINT32, int, float*, float*);
std::string key_of(const TextStyle& s) { return s.family + '|' + std::to_string(s.size) + '|' + std::to_string(static_cast<int>(s.weight)) + (s.italic ? "i" : "n"); }
} // namespace

std::shared_ptr<DirectWriteTextMeasurer> DirectWriteTextMeasurer::try_create() {
    if (!NativeLibrary::proc<MeasureFn>("iUIText_MeasureEx") || !NativeLibrary::proc<MetricsFn>("iUIText_FontMetrics")) return nullptr;
    return std::make_shared<DirectWriteTextMeasurer>();
}

float DirectWriteTextMeasurer::width(std::string_view utf8, const TextStyle& style) const {
    if (utf8.empty()) return 0.f;
    const std::string key = key_of(style) + '#' + std::string(utf8);
    if (auto it = width_cache_.find(key); it != width_cache_.end()) return it->second;
    static const auto fn = NativeLibrary::proc<MeasureFn>("iUIText_MeasureEx");
    float w = -1.f;
    if (fn) {
        const std::wstring text = to_wide(utf8), family = to_wide(style.family.empty() ? "Segoe UI" : style.family);
        if (FAILED(fn(family.c_str(), style.size, static_cast<UINT32>(style.weight), style.italic ? 1 : 0, text.c_str(), static_cast<UINT32>(text.size()),
                      nullptr, nullptr, 0, &w))) w = -1.f;
    }
    if (w < 0.f) return fallback_.width(utf8, style);
    if (width_cache_.size() > 8192) width_cache_.clear();
    width_cache_[key] = w;
    return w;
}

FontMetrics DirectWriteTextMeasurer::metrics(const TextStyle& style) const {
    const std::string key = key_of(style);
    if (auto it = metrics_cache_.find(key); it != metrics_cache_.end()) return it->second;
    static const auto fn = NativeLibrary::proc<MetricsFn>("iUIText_FontMetrics");
    float line = 0, baseline = 0;
    if (fn) {
        const std::wstring family = to_wide(style.family.empty() ? "Segoe UI" : style.family);
        if (FAILED(fn(family.c_str(), style.size, static_cast<UINT32>(style.weight), style.italic ? 1 : 0, &line, &baseline))) line = 0;
    }
    if (line <= 0.f) return fallback_.metrics(style);
    const FontMetrics m{baseline, line - baseline, line};
    metrics_cache_[key] = m;
    return m;
}

} // namespace iui::win32
