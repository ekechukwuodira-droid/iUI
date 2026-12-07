// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// TextFeatures.h
// Typography for DirectWrite text: OpenType features, language and reading direction.
//
// iDraw hands a text piece's typography over inside its font string after U+001F:
//     family \x1F features \x1F language \x1F rtl        (rtl: "1" right to left, else "0")
// "features" is a comma list such as "liga=0, smcp, ss01, frac"; a bare tag means 1, "tag=n" sets the value
// (later entries win). The family alone (no U+001F) is plain text.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <string>
#include <vector>
#include <map>

namespace iui {

struct TextSpec {
    std::wstring family;
    std::wstring features;
    std::wstring language;
    bool rtl = false;
};

inline std::wstring Utf8ToWide(const char* s) {
    if (!s || !*s) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    if (n <= 1) return std::wstring();
    std::wstring w((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s, -1, w.data(), n);
    w.resize((size_t)n - 1);
    return w;
}

/// Splits "family\x1Ffeatures\x1Flang\x1Frtl". The family defaults to `fallback` when empty.
inline TextSpec ParseTextSpec(const std::wstring& font, const wchar_t* fallback) {
    TextSpec t;
    std::vector<std::wstring> parts;
    size_t from = 0;
    for (;;) {
        size_t at = font.find(L'\x1F', from);
        if (at == std::wstring::npos) { parts.push_back(font.substr(from)); break; }
        parts.push_back(font.substr(from, at - from));
        from = at + 1;
    }
    t.family = parts.size() > 0 && !parts[0].empty() ? parts[0] : std::wstring(fallback ? fallback : L"Segoe UI");
    if (parts.size() > 1) t.features = parts[1];
    if (parts.size() > 2) t.language = parts[2];
    if (parts.size() > 3) t.rtl = parts[3] == L"1";
    return t;
}

/// The features of a comma list as DirectWrite settings (later entries replace earlier ones with the same tag).
inline std::vector<DWRITE_FONT_FEATURE> ParseFeatures(const std::wstring& list) {
    std::map<UINT32, UINT32> byTag;
    std::vector<UINT32> order;
    size_t i = 0;
    while (i < list.size()) {
        while (i < list.size() && (list[i] == L' ' || list[i] == L',' || list[i] == L'\t')) ++i;
        size_t j = i;
        while (j < list.size() && list[j] != L',') ++j;
        std::wstring item = list.substr(i, j - i);
        i = j;
        while (!item.empty() && (item.back() == L' ' || item.back() == L'\t')) item.pop_back();
        if (item.size() < 4) continue;
        wchar_t tag[4];
        for (int k = 0; k < 4; ++k) tag[k] = item[(size_t)k] < 128 ? item[(size_t)k] : L' ';
        UINT32 value = 1;
        size_t eq = item.find(L'=');
        if (eq != std::wstring::npos) value = (UINT32)_wtoi(item.c_str() + eq + 1);
        else if (item.size() > 4 && item[4] != L' ') continue;   // not a tag
        UINT32 key = (UINT32)(unsigned char)tag[0] | ((UINT32)(unsigned char)tag[1] << 8) | ((UINT32)(unsigned char)tag[2] << 16) | ((UINT32)(unsigned char)tag[3] << 24);
        if (!byTag.count(key)) order.push_back(key);
        byTag[key] = value;
    }
    std::vector<DWRITE_FONT_FEATURE> out;
    for (UINT32 key : order) { DWRITE_FONT_FEATURE f; f.nameTag = (DWRITE_FONT_FEATURE_TAG)key; f.parameter = byTag[key]; out.push_back(f); }
    return out;
}

/// Applies the features to a whole layout.
inline void ApplyFeatures(IDWriteFactory* factory, IDWriteTextLayout* layout, const std::wstring& features, UINT32 length) {
    if (!factory || !layout || features.empty() || length == 0) return;
    auto list = ParseFeatures(features);
    if (list.empty()) return;
    Microsoft::WRL::ComPtr<IDWriteTypography> typo;
    if (FAILED(factory->CreateTypography(typo.GetAddressOf()))) return;
    for (auto& f : list) typo->AddFontFeature(f);
    DWRITE_TEXT_RANGE all{0, length};
    layout->SetTypography(typo.Get(), all);
}

}  // namespace iui
