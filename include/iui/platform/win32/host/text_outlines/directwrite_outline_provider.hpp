// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <optional>
#include <string>
#include "iui/core/platform/platform.hpp"

namespace iui::win32 {

/// Glyph outlines from iUI.Native.dll (iUIText_Outline), matching DirectWrite rendering.
class DirectWriteOutlineProvider final : public ITextOutlineProvider {
public:
    DirectWriteOutlineProvider();
    ~DirectWriteOutlineProvider() override;

    bool is_available() const override;
    std::optional<std::string> get_outline(const std::string& text, const std::string& family,
                                           float size, int weight, bool italic) override;

private:
    using OutlineFn = int(__stdcall*)(const wchar_t* family, float size, unsigned int weight, int italic,
                                      const wchar_t* text, char* output, int capacity);
    void* module_ = nullptr;
    OutlineFn fn_ = nullptr;
};

} // namespace iui::win32
