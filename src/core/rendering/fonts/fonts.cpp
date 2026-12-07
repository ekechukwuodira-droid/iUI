// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/rendering/fonts/fonts.hpp"
#include <cctype>
#include <cstdio>
#include <cstdlib>

namespace iui {

namespace {
bool g_loaded = false;
int g_platform_ver = -1;
std::vector<std::string> g_families;
std::string g_source = "fallback";

bool iequals(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    }
    return true;
}
} // namespace

const std::vector<std::string>& InstalledFonts::fallback() {
    static const std::vector<std::string> kFallback = {
        "Arial", "Arial Black", "Calibri", "Cambria", "Candara", "Comic Sans MS", "Consolas", "Constantia",
        "Corbel", "Courier New", "Georgia", "Impact", "Lucida Console", "Palatino Linotype", "Segoe Print",
        "Segoe Script", "Segoe UI", "Tahoma", "Times New Roman", "Trebuchet MS", "Verdana"
    };
    return kFallback;
}

const std::vector<std::string>& InstalledFonts::families() {
    if (!g_loaded || g_platform_ver != PlatformServices::version()) {
        g_platform_ver = PlatformServices::version();
        g_loaded = true;
        if (auto* cat = PlatformServices::fonts()) {
            try {
                auto names = cat->families();
                if (!names.empty()) {
                    g_families = std::move(names);
                    g_source = cat->source();
                    return g_families;
                }
            } catch (...) {}
        }
        g_families = fallback();
        g_source = "fallback";
    }
    return g_families;
}

std::string InstalledFonts::source() {
    (void)families();
    return g_source;
}

void InstalledFonts::refresh() { g_loaded = false; }

bool InstalledFonts::is_installed(std::string_view family) {
    for (const auto& f : families()) {
        if (iequals(f, family)) return true;
    }
    return false;
}

bool TextOutlines::is_available() {
    auto* p = PlatformServices::text_outlines();
    return p && p->is_available();
}

std::optional<std::string> TextOutlines::get(const std::string& text, const std::string& family,
                                             float size, int weight, bool italic) {
    if (text.empty()) return std::nullopt;
    auto* p = PlatformServices::text_outlines();
    return p ? p->get_outline(text, family, size, weight, italic) : std::nullopt;
}

std::string TextOutlines::transform(std::string_view data, double scale, double dx, double dy) {
    std::string out;
    out.reserve(data.size() + 32);
    bool even = true;
    std::size_t i = 0;
    while (i < data.size()) {
        while (i < data.size() && (std::isspace(static_cast<unsigned char>(data[i])) || data[i] == ',')) ++i;
        if (i >= data.size()) break;
        char c = data[i];
        if (std::isalpha(static_cast<unsigned char>(c))) {
            out.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
            out.push_back(' ');
            even = true;
            ++i;
            continue;
        }
        std::size_t start = i;
        if (c == '+' || c == '-') ++i;
        while (i < data.size() && (std::isdigit(static_cast<unsigned char>(data[i])) || data[i] == '.')) ++i;
        if (i < data.size() && (data[i] == 'e' || data[i] == 'E')) {
            ++i;
            if (i < data.size() && (data[i] == '+' || data[i] == '-')) ++i;
            while (i < data.size() && std::isdigit(static_cast<unsigned char>(data[i]))) ++i;
        }
        std::string num_str(data.substr(start, i - start));
        double n = std::strtod(num_str.c_str(), nullptr);
        n = even ? (n * scale + dx) : (n * scale + dy);
        even = !even;
        char buf[48];
        std::snprintf(buf, sizeof buf, "%.5g ", n);
        out += buf;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

} // namespace iui
