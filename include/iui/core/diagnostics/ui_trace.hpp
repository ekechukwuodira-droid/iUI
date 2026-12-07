// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <string_view>

namespace iui {

/// Opt-in breadcrumb trace for crash diagnostics. Enabled when IUI_TRACE=1 or %TEMP%/iUI-trace.on exists.
class UITrace {
public:
    static bool enabled();
    static void write(std::string_view text);
};

} // namespace iui
