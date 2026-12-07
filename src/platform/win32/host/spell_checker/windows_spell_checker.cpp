// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/platform/win32/host/spell_checker/windows_spell_checker.hpp"
#include <windows.h>
#include <objbase.h>
#include <spellcheck.h>
#include <algorithm>
#include <cctype>
#include "win32_util.hpp"

namespace iui::win32 {

namespace {
std::string to_lower_tag(const std::string& s) {
    std::string out = s;
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

std::string primary_subtag(const std::string& tag) {
    auto dash = tag.find('-');
    return to_lower_tag(dash == std::string::npos ? tag : tag.substr(0, dash));
}

// Convert UTF-16 code-unit offsets back to UTF-8 byte offsets.
std::pair<int, int> utf16_span_to_utf8(const std::wstring& w, std::size_t start16, std::size_t len16) {
    auto byte_len = [&](std::size_t units) -> int {
        if (units == 0) return 0;
        return WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(units), nullptr, 0, nullptr, nullptr);
    };
    int b0 = byte_len(std::min(start16, w.size()));
    int b1 = byte_len(std::min(start16 + len16, w.size()));
    return {b0, std::max(0, b1 - b0)};
}
} // namespace

WindowsSpellChecker::~WindowsSpellChecker() {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& [k, p] : checkers_) {
        if (p) p->Release();
    }
    checkers_.clear();
    if (factory_) {
        factory_->Release();
        factory_ = nullptr;
    }
}

ISpellChecker* WindowsSpellChecker::checker_for(const std::string& tag) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::string key = to_lower_tag(tag);
    auto it = checkers_.find(key);
    if (it != checkers_.end()) return it->second;

    if (!factory_tried_) {
        factory_tried_ = true;
        HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        (void)hr;
        CoCreateInstance(__uuidof(SpellCheckerFactory), nullptr, CLSCTX_INPROC_SERVER,
                         __uuidof(ISpellCheckerFactory), reinterpret_cast<void**>(&factory_));
    }

    ISpellChecker* checker = nullptr;
    if (factory_) {
        std::vector<std::string> candidates = {tag};
        auto dash = tag.find('-');
        if (dash != std::string::npos) candidates.push_back(tag.substr(0, dash));
        if (primary_subtag(tag) == "en") {
            candidates.push_back("en-GB");
            candidates.push_back("en-US");
        }
        for (const auto& cand : candidates) {
            std::wstring wcand = to_wide(cand);
            BOOL supported = FALSE;
            if (SUCCEEDED(factory_->IsSupported(wcand.c_str(), &supported)) && supported) {
                if (SUCCEEDED(factory_->CreateSpellChecker(wcand.c_str(), &checker)) && checker) break;
            }
        }
    }
    checkers_[key] = checker;
    return checker;
}

bool WindowsSpellChecker::is_available(const std::string& language_tag) {
    return checker_for(language_tag) != nullptr;
}

std::vector<std::pair<int, int>> WindowsSpellChecker::check(const std::string& language_tag, const std::string& utf8) {
    std::vector<std::pair<int, int>> out;
    ISpellChecker* wc = checker_for(language_tag);
    if (!wc || utf8.empty()) return out;
    std::wstring wtext = to_wide(utf8);
    IEnumSpellingError* errors = nullptr;
    if (FAILED(wc->Check(wtext.c_str(), &errors)) || !errors) return out;
    ISpellingError* err = nullptr;
    while (errors->Next(&err) == S_OK && err) {
        ULONG start = 0, len = 0;
        if (SUCCEEDED(err->get_StartIndex(&start)) && SUCCEEDED(err->get_Length(&len))) {
            if (start + len <= wtext.size()) out.push_back(utf16_span_to_utf8(wtext, start, len));
        }
        err->Release();
        err = nullptr;
    }
    errors->Release();
    return out;
}

std::vector<std::string> WindowsSpellChecker::suggest(const std::string& language_tag, const std::string& word, int max) {
    std::vector<std::string> out;
    ISpellChecker* wc = checker_for(language_tag);
    if (!wc || word.empty() || max <= 0) return out;
    std::wstring wword = to_wide(word);
    IEnumString* en = nullptr;
    if (FAILED(wc->Suggest(wword.c_str(), &en)) || !en) return out;
    LPOLESTR item = nullptr;
    ULONG fetched = 0;
    while (static_cast<int>(out.size()) < max && en->Next(1, &item, &fetched) == S_OK && fetched == 1 && item) {
        out.push_back(to_utf8(item));
        CoTaskMemFree(item);
        item = nullptr;
    }
    en->Release();
    return out;
}

} // namespace iui::win32
