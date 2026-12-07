// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/platform/win32/host/text_outlines/directwrite_outline_provider.hpp"
#include <windows.h>
#include <algorithm>
#include "win32_util.hpp"

namespace iui::win32 {

DirectWriteOutlineProvider::DirectWriteOutlineProvider() {
    module_ = NativeLibrary::module();
    fn_ = NativeLibrary::proc<OutlineFn>("iUIText_Outline");
}

DirectWriteOutlineProvider::~DirectWriteOutlineProvider() = default;

bool DirectWriteOutlineProvider::is_available() const {
    if (!fn_) return false;
    return fn_(L"Arial", 10.f, 400u, 0, L"a", nullptr, 0) >= 0;
}

std::optional<std::string> DirectWriteOutlineProvider::get_outline(const std::string& text, const std::string& family,
                                                                   float size, int weight, bool italic) {
    if (!fn_ || text.empty()) return std::nullopt;
    std::wstring wfam = to_wide(family.empty() ? "Segoe UI" : family);
    std::wstring wtxt = to_wide(text);
    int needed = fn_(wfam.c_str(), size, static_cast<unsigned int>(weight), italic ? 1 : 0, wtxt.c_str(), nullptr, 0);
    if (needed < 0) return std::nullopt;
    if (needed == 0) return std::string{};
    std::string buf(static_cast<std::size_t>(needed) + 1, '\0');
    int written = fn_(wfam.c_str(), size, static_cast<unsigned int>(weight), italic ? 1 : 0,
                      wtxt.c_str(), buf.data(), static_cast<int>(buf.size()));
    if (written < 0) return std::nullopt;
    buf.resize(static_cast<std::size_t>(std::min(written, needed)));
    return buf;
}

} // namespace iui::win32
