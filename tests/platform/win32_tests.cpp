// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// The pure part of the Windows connector, tested on any OS.
#include "check.hpp"
#include <cstddef>
#include <cstring>
#include "iui/platform/win32/native_commands.hpp"
#include "iui/platform/win32/translator.hpp"
#include "iui/platform/win32/window_styles.hpp"

using namespace iui;
using namespace iui::win32;

int main() {
    CHECK(key_from_virtual_key('A') == Keys::A && key_from_virtual_key(0x1B) == Keys::Escape && key_from_virtual_key(0x70) == Keys::F1, "virtual keys map to Keys");
    CHECK(key_from_virtual_key(0) == Keys::None && key_from_virtual_key(0xFF) == Keys::None && key_from_virtual_key(0x07) == Keys::None, "unknown codes map to None");
    auto kl = parse_key_lparam((1LL << 30) | (1LL << 24) | (0x2ELL << 16));
    CHECK(kl.is_repeat && kl.is_extended && kl.scan_code == 0x2E, "key lParam flags");
    auto b = buttons_from_wparam(MK_LBUTTON | MK_XBUTTON2);
    CHECK(has_flag(b, PointerButtons::Left) && has_flag(b, PointerButtons::X2) && !has_flag(b, PointerButtons::Right), "held buttons from wParam");
    CHECK(shift_from_wparam(MK_SHIFT) && ctrl_from_wparam(MK_CONTROL) && !ctrl_from_wparam(MK_SHIFT), "modifier flags");
    CHECK(xbutton_from_wparam(2LL << 16) == PointerButton::X2 && xbutton_from_wparam(1LL << 16) == PointerButton::X1, "X buttons");
    auto p = point_from_lparam((static_cast<std::int64_t>(static_cast<std::uint16_t>(-20)) << 16) | static_cast<std::uint16_t>(300));
    CHECK(p.first == 300 && p.second == -20, "signed packed coordinates (negative on secondary monitors)");
    CHECK(wheel_delta_from_wparam(static_cast<std::int64_t>(static_cast<std::uint16_t>(-120)) << 16) == -120, "signed wheel delta");
    auto d = to_dips(150, 75, 1.5f);
    CHECK_NEAR(d.x, 100, 1e-5, "pixels to DIPs"); CHECK_NEAR(d.y, 50, 1e-5, "pixels to DIPs (y)");
    CHECK_NEAR(pen_pressure(512, PEN_MASK_PRESSURE, true), 0.5, 1e-6, "pen pressure scales to 0..1");
    CHECK(pen_pressure(0, 0, true) == 0.5f && pen_pressure(0, 0, false) == 0.f, "no sensor: 0.5 in contact, 0 hovering");
    CHECK(pen_is_eraser(PEN_FLAG_INVERTED) && pen_barrel(PEN_FLAG_BARREL) && !pen_barrel(0), "pen flags");
    auto m = himetric_to_screen(500, 250, 0, 0, 1000, 500, 100, 200, 300, 400);
    CHECK(m && std::fabs(m->first - 200) < 1e-4 && std::fabs(m->second - 300) < 1e-4, "HIMETRIC to sub-pixel screen position");
    CHECK(!himetric_to_screen(1, 1, 0, 0, 0, 0, 0, 0, 10, 10).has_value(), "degenerate device rectangle");

    WindowOptions normal; auto ns = compute_window_styles(normal);
    CHECK((ns.first & WS_THICKFRAME) && (ns.first & WS_MAXIMIZEBOX) && (ns.second & WS_EX_APPWINDOW), "normal windows are resizable with a taskbar button");
    WindowOptions fixed; fixed.resizable = false; auto fs = compute_window_styles(fixed);
    CHECK(!(fs.first & WS_THICKFRAME) && !(fs.first & WS_MAXIMIZEBOX), "fixed-size windows lose the sizing frame");
    WindowOptions popup; popup.kind = WindowKind::Popup; auto ps = compute_window_styles(popup);
    CHECK((ps.first & WS_POPUP) && (ps.second & WS_EX_NOACTIVATE) && (ps.second & WS_EX_TOPMOST) && !(ps.second & WS_EX_APPWINDOW), "popups are topmost, never activate, no taskbar button");
    WindowOptions dlg; dlg.kind = WindowKind::Dialog; auto ds = compute_window_styles(dlg);
    CHECK((ds.second & WS_EX_DLGMODALFRAME) && !(ds.first & WS_THICKFRAME), "dialogs have the modal frame and are fixed by default");
    // ---- the flat ABI must match native/windows/include/framework/FrameworkTypes.h exactly
    static_assert(sizeof(NativeRectF) == 16, "RectF is four floats");
    static_assert(offsetof(NativeDrawCommand, bounds) == 4 && offsetof(NativeDrawCommand, color) == 20 && offsetof(NativeDrawCommand, thickness) == 24 &&
                  offsetof(NativeDrawCommand, font_size) == 28 && offsetof(NativeDrawCommand, font_weight) == 32 && offsetof(NativeDrawCommand, italic) == 36, "leading fields");
    if constexpr (sizeof(void*) == 8) {
        static_assert(offsetof(NativeDrawCommand, text_utf8) == 40 && offsetof(NativeDrawCommand, font_family_utf8) == 48 &&
                      offsetof(NativeDrawCommand, image_stretch) == 56 && offsetof(NativeDrawCommand, opacity) == 60 && sizeof(NativeDrawCommand) == 64, "x64 layout");
    }
    DisplayList list;
    DrawingContext dc(list);
    dc.fill_rect({10, 20, 30, 40}, rgb(0xFF0000), 0.5f, 4.f);
    dc.line({1, 2}, {11, 22}, rgb(0x00FF00), 2.f);
    dc.text({0, 0, 50, 14}, "Ag", rgb(0x000000), 13.f, 700.f, "Consolas", true);
    PathData arc; arc.move_to(0, 0).line_to(5, 5);
    dc.stroke_path(arc.str(), rgb(0x0000FF), Matrix::translation(3, 4), 1.5f);
    dc.draw_rgba_surface({0, 0, 640, 360}, 7);
    dc.push_clip({1, 1, 2, 2}); dc.pop_clip();
    auto block = convert_commands(list.commands());
    const auto& n = block.commands;
    CHECK(n[0].kind == 0 && n[0].bounds.right == 40 && n[0].bounds.bottom == 60 && n[0].font_size == 4.f && n[0].opacity == 0.5f, "FillRect carries bounds, radius and opacity");
    CHECK(n[1].kind == 10 && n[1].bounds.left == 1 && n[1].bounds.top == 2 && n[1].bounds.right == 11 && n[1].bounds.bottom == 22, "Line carries its endpoints");
    CHECK(n[2].kind == 2 && std::strcmp(n[2].text_utf8, "Ag") == 0 && std::strcmp(n[2].font_family_utf8, "Consolas") == 0 && n[2].font_weight == 700 && n[2].italic == 1, "Text carries UTF-8 strings, weight and italic");
    CHECK(n[3].kind == 6 && n[3].thickness == 3.f && n[3].font_size == 4.f && n[4].kind == 13 && n[5].kind == 7, "a transformed path is wrapped in PushTransform/PopTransform");
    CHECK(n[6].kind == 15 && n[6].font_weight == 7 && n[6].image_stretch == 1, "RGBA surface id travels in font_weight");
    CHECK(n[7].kind == 4 && n[8].kind == 5, "clips map across");
    CHECK(block.strings.size() >= 3, "string storage outlives the conversion call");
    auto dirty = to_native_dirty({{10.2f, 5.7f, 20.1f, 10.1f}});
    CHECK(dirty[0].left == 10 && dirty[0].top == 5 && dirty[0].right == 31 && dirty[0].bottom == 16, "dirty rectangles expand to whole pixels");
    CHECK(needs_device_recovery(static_cast<std::int32_t>(0x887A0005u)) && !needs_device_recovery(0) && !needs_device_recovery(static_cast<std::int32_t>(0x80004005u)), "only device loss needs recovery");

    // ---- GDI update region parsing (RGNDATAHEADER + RECTs)
    std::uint8_t rgn[32 + 32] = {};
    std::int32_t hdr[8] = {32, 1, 2, 32, 0, 0, 100, 50};
    std::int32_t rects[8] = {0, 0, 50, 50, 60, 10, 100, 40};
    std::memcpy(rgn, hdr, 32); std::memcpy(rgn + 32, rects, 32);
    auto rr = parse_region_rects(rgn, sizeof rgn);
    CHECK(rr.size() == 2 && rr[1][0] == 60 && rr[1][3] == 40, "region data parses into separate rectangles");
    CHECK(parse_region_rects(rgn, 40).size() == 0 && parse_region_rects(nullptr, 0).empty(), "truncated region data is ignored");

    // ---- RGBA upload bounds validation + ABI version check (H1 / M5)
    std::uint32_t eff_stride = 0;
    CHECK(kNativeAbiVersion == 1 && sizeof(NativeDrawCommand) >= 64, "native command ABI constants valid");
    CHECK(validate_rgba_upload(10, 4, 160, 0, eff_stride) && eff_stride == 40, "packed RGBA buffer validates and resolves stride");
    CHECK(validate_rgba_upload(10, 4, 3 * 64 + 40, 64, eff_stride) && eff_stride == 64, "padded stride validates exact last-row byte count");
    CHECK(!validate_rgba_upload(10, 4, 159, 0, eff_stride), "short RGBA buffer rejected");
    CHECK(!validate_rgba_upload(10, 4, 400, 36, eff_stride), "stride smaller than width * 4 rejected");
    CHECK(!validate_rgba_upload(0, 4, 400, 0, eff_stride), "zero-width RGBA buffer rejected");
    CHECK(!validate_rgba_upload(0x40000001u, 1, 16, 0, eff_stride), "overflowing width * 4 rejected");
    return finish("iui-win32-pure");
}
