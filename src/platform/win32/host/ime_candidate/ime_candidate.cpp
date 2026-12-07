// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/platform/win32/host/ime_candidate/ime_candidate.hpp"
#include <imm.h>
#include <cmath>
#include <cstring>
#include "win32_util.hpp"

namespace iui::win32 {

void Win32ImeCandidateHelper::set_caret_rect(HWND hwnd, const Rect& caret_dips, float dpi_scale) {
    if (!hwnd) return;
    HIMC himc = ImmGetContext(hwnd);
    if (!himc) return;
    float s = dpi_scale > 0.f ? dpi_scale : 1.f;
    LONG x = static_cast<LONG>(std::lround(caret_dips.x * s));
    LONG y = static_cast<LONG>(std::lround(caret_dips.y * s));
    LONG r = static_cast<LONG>(std::lround(caret_dips.right() * s));
    LONG b = static_cast<LONG>(std::lround(caret_dips.bottom() * s));

    COMPOSITIONFORM cf{};
    cf.dwStyle = CFS_POINT;
    cf.ptCurrentPos = {x, y};
    ImmSetCompositionWindow(himc, &cf);

    CANDIDATEFORM cand{};
    cand.dwIndex = 0;
    cand.dwStyle = CFS_EXCLUDE;
    cand.ptCurrentPos = {x, b};
    cand.rcArea = {x, y, r, b};
    ImmSetCandidateWindow(himc, &cand);

    ImmReleaseContext(hwnd, himc);
}

void Win32ImeCandidateHelper::cancel_composition(HWND hwnd) {
    if (!hwnd) return;
    if (HIMC himc = ImmGetContext(hwnd)) {
        ImmNotifyIME(himc, NI_COMPOSITIONSTR, CPS_CANCEL, 0);
        ImmReleaseContext(hwnd, himc);
    }
}

HCURSOR Win32CustomCursor::load_from_file(const std::string& utf8_path) {
    if (utf8_path.empty()) return nullptr;
    std::wstring wpath = to_wide(utf8_path);
    return static_cast<HCURSOR>(LoadImageW(nullptr, wpath.c_str(), IMAGE_CURSOR, 0, 0, LR_LOADFROMFILE | LR_DEFAULTSIZE));
}

HCURSOR Win32CustomCursor::create_from_argb(int width, int height, const std::vector<std::uint32_t>& argb, int hot_x, int hot_y) {
    if (width <= 0 || height <= 0 || static_cast<int>(argb.size()) != width * height) return nullptr;
    BITMAPV5HEADER bi{};
    bi.bV5Size = sizeof(BITMAPV5HEADER);
    bi.bV5Width = width;
    bi.bV5Height = -height; // top-down
    bi.bV5Planes = 1;
    bi.bV5BitCount = 32;
    bi.bV5Compression = BI_BITFIELDS;
    bi.bV5RedMask = 0x00FF0000u;
    bi.bV5GreenMask = 0x0000FF00u;
    bi.bV5BlueMask = 0x000000FFu;
    bi.bV5AlphaMask = 0xFF000000u;

    void* bits = nullptr;
    HDC hdc = GetDC(nullptr);
    HBITMAP color_bmp = CreateDIBSection(hdc, reinterpret_cast<BITMAPINFO*>(&bi), DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(nullptr, hdc);
    if (!color_bmp || !bits) {
        if (color_bmp) DeleteObject(color_bmp);
        return nullptr;
    }
    std::memcpy(bits, argb.data(), argb.size() * sizeof(std::uint32_t));
    HBITMAP mask_bmp = CreateBitmap(width, height, 1, 1, nullptr);

    ICONINFO ii{};
    ii.fIcon = FALSE;
    ii.xHotspot = static_cast<DWORD>(hot_x);
    ii.yHotspot = static_cast<DWORD>(hot_y);
    ii.hbmMask = mask_bmp;
    ii.hbmColor = color_bmp;
    HCURSOR cur = static_cast<HCURSOR>(CreateIconIndirect(&ii));

    DeleteObject(color_bmp);
    if (mask_bmp) DeleteObject(mask_bmp);
    return cur;
}

} // namespace iui::win32
