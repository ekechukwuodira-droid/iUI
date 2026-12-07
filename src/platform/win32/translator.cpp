// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/platform/win32/translator.hpp"
#include <algorithm>
#include <cstring>

namespace iui::win32 {

Keys key_from_virtual_key(int vk) {
    const bool defined =
        vk == 8 || vk == 9 || vk == 13 || (vk >= 16 && vk <= 18) || vk == 27 || (vk >= 32 && vk <= 40) || vk == 46 ||
        (vk >= 48 && vk <= 57) || (vk >= 65 && vk <= 90) || vk == 93 || (vk >= 96 && vk <= 107) || (vk >= 109 && vk <= 135) ||
        vk == 187 || vk == 189;
    return defined ? static_cast<Keys>(vk) : Keys::None;
}

KeyLParam parse_key_lparam(std::int64_t lp) { return {((lp >> 30) & 1) != 0, ((lp >> 24) & 1) != 0, static_cast<int>((lp >> 16) & 0xFF)}; }

PointerButtons buttons_from_wparam(std::int64_t wp) {
    const int k = static_cast<int>(wp & 0xFFFF);
    PointerButtons b = PointerButtons::None;
    if (k & MK_LBUTTON) b |= PointerButtons::Left;
    if (k & MK_RBUTTON) b |= PointerButtons::Right;
    if (k & MK_MBUTTON) b |= PointerButtons::Middle;
    if (k & MK_XBUTTON1) b |= PointerButtons::X1;
    if (k & MK_XBUTTON2) b |= PointerButtons::X2;
    return b;
}

PointerButton xbutton_from_wparam(std::int64_t wp) { return ((wp >> 16) & 0xFFFF) == 2 ? PointerButton::X2 : PointerButton::X1; }

std::pair<int, int> point_from_lparam(std::int64_t lp) {
    return {static_cast<std::int16_t>(lp & 0xFFFF), static_cast<std::int16_t>((lp >> 16) & 0xFFFF)};
}

int wheel_delta_from_wparam(std::int64_t wp) { return static_cast<std::int16_t>((wp >> 16) & 0xFFFF); }

Point to_dips(float x, float y, float s) { return s > 0 ? Point{x / s, y / s} : Point{x, y}; }

PointerButtons to_flag(PointerButton b) {
    switch (b) {
        case PointerButton::Left: return PointerButtons::Left;
        case PointerButton::Right: return PointerButtons::Right;
        case PointerButton::Middle: return PointerButtons::Middle;
        case PointerButton::X1: return PointerButtons::X1;
        case PointerButton::X2: return PointerButtons::X2;
        default: return PointerButtons::None;
    }
}

float pen_pressure(std::uint32_t pressure, std::uint32_t mask, bool in_contact) {
    return (mask & PEN_MASK_PRESSURE) ? std::clamp(static_cast<float>(pressure) / 1024.f, 0.f, 1.f) : (in_contact ? 0.5f : 0.f);
}

std::optional<std::pair<float, float>> himetric_to_screen(int hx, int hy, int dl, int dt, int dr, int db, int sl, int st, int sr, int sb) {
    const int dw = dr - dl, dh = db - dt;
    if (dw <= 0 || dh <= 0) return std::nullopt;
    return std::make_pair(static_cast<float>(sl) + static_cast<float>(hx - dl) * static_cast<float>(sr - sl) / static_cast<float>(dw),
                          static_cast<float>(st) + static_cast<float>(hy - dt) * static_cast<float>(sb - st) / static_cast<float>(dh));
}

std::vector<std::array<int, 4>> parse_region_rects(const std::uint8_t* d, std::size_t size) {
    std::vector<std::array<int, 4>> out;
    constexpr std::size_t kHeader = 32;           // RGNDATAHEADER: dwSize, iType, nCount, nRgnSize, rcBound(16)
    if (!d || size < kHeader) return out;
    auto i32 = [&](std::size_t off) { std::int32_t v; std::memcpy(&v, d + off, 4); return v; };
    const std::int32_t header_size = i32(0), count = i32(8);
    if (header_size < static_cast<std::int32_t>(kHeader) || count < 0) return out;
    for (std::int32_t i = 0; i < count; ++i) {
        const std::size_t off = static_cast<std::size_t>(header_size) + static_cast<std::size_t>(i) * 16;
        if (off + 16 > size) break;
        out.push_back({i32(off), i32(off + 4), i32(off + 8), i32(off + 12)});
    }
    return out;
}

} // namespace iui::win32
