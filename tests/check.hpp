// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#if defined(_MSC_VER) && defined(_DEBUG)
#include <crtdbg.h>
#endif

namespace iui_test_detail {
struct HeadlessAssertInit {
    HeadlessAssertInit() {
#if defined(_MSC_VER) && defined(_DEBUG)
        _CrtSetReportMode(_CRT_WARN, _CRTDBG_MODE_FILE);
        _CrtSetReportFile(_CRT_WARN, _CRTDBG_FILE_STDERR);
        _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
        _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
        _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
        _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
        _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif
    }
};
inline HeadlessAssertInit g_headless_assert_init;
} // namespace iui_test_detail

inline int g_checks = 0, g_failures = 0;
#define CHECK(cond, msg) do { ++g_checks; if (!(cond)) { ++g_failures; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, msg); } } while (0)
#define CHECK_NEAR(a, b, eps, msg) do { ++g_checks; if (!(std::fabs(static_cast<double>(a) - static_cast<double>(b)) <= (eps))) { ++g_failures; \
    std::printf("FAIL %s:%d  %s (got %g, expected %g)\n", __FILE__, __LINE__, msg, static_cast<double>(a), static_cast<double>(b)); } } while (0)
#define CHECK_EQ(a, b, msg) do { ++g_checks; if (!((a) == (b))) { ++g_failures; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, msg); } } while (0)
inline int finish(const char* suite) {
    std::printf("%s: %d checks, %d failed\n", suite, g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
