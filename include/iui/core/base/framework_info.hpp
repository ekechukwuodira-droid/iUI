// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <string_view>

namespace iui {

struct FrameworkInfo {
    static constexpr std::string_view kName = "iUI";
    static constexpr std::string_view kVersion = "1.0.0";
    /// The core is platform-neutral; see PlatformServices::current() for the active connector.
    static constexpr std::string_view kPlatform = "Portable";
};

} // namespace iui
