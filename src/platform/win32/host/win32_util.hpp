// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// Internal helpers for the Windows host (UTF conversion, safe DLL loading with cached exports).
#pragma once
#include <windows.h>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>

namespace iui::win32 {

inline std::wstring to_wide(std::string_view utf8) {
    if (utf8.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    std::wstring w(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), w.data(), n);
    return w;
}

inline std::string to_utf8(std::wstring_view wide) {
    if (wide.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<std::size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), s.data(), n, nullptr, nullptr);
    return s;
}

/// iUI.Native.dll (native/windows): the Direct2D renderer and DirectWrite text exports.
/// Loaded strictly from the executable's directory with LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32
/// to prevent current-directory / PATH DLL planting; export pointers are cached once.
class NativeLibrary {
public:
    static HMODULE module() {
        static HMODULE m = load_safe();
        return m;
    }

    template <class F>
    static F proc(const char* name) {
        if (!name || !*name) return nullptr;
        HMODULE m = module();
        if (!m) return nullptr;
        static std::mutex cache_mutex;
        static std::unordered_map<std::string, FARPROC> cache;
        std::lock_guard<std::mutex> lock(cache_mutex);
        auto it = cache.find(name);
        if (it != cache.end()) return reinterpret_cast<F>(it->second);
        FARPROC p = GetProcAddress(m, name);
        cache.emplace(name, p);
        return reinterpret_cast<F>(p);
    }

private:
    static HMODULE load_safe() {
        if (HMODULE existing = GetModuleHandleW(L"iUI.Native.dll")) return existing;
        std::wstring path(MAX_PATH, L'\0');
        DWORD len = 0;
        for (;;) {
            len = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
            if (len == 0) return nullptr;
            if (len < path.size()) { path.resize(len); break; }
            path.resize(path.size() * 2);
        }
        const std::size_t slash = path.find_last_of(L"\\/");
        if (slash == std::wstring::npos) return nullptr;
        path.resize(slash + 1);
        path += L"iUI.Native.dll";
#ifndef LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR
        constexpr DWORD kSearchFlags = 0x00000100 | 0x00000800;
#else
        constexpr DWORD kSearchFlags = LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32;
#endif
        return LoadLibraryExW(path.c_str(), nullptr, kSearchFlags);
    }
};

} // namespace iui::win32
