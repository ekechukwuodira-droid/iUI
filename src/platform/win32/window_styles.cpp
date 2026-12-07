// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/platform/win32/window_styles.hpp"

namespace iui::win32 {

std::pair<std::uint32_t, std::uint32_t> compute_window_styles(const WindowOptions& o) {
    std::uint32_t style = 0, ex = 0;
    switch (o.kind) {
        case WindowKind::Tool:
            style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU; ex |= WS_EX_TOOLWINDOW;
            if (o.is_resizable()) style |= WS_THICKFRAME;
            break;
        case WindowKind::Dialog:
            style = WS_POPUP | WS_CAPTION | WS_SYSMENU; ex |= WS_EX_DLGMODALFRAME;
            if (o.is_resizable()) style |= WS_THICKFRAME;
            break;
        case WindowKind::Popup:
            style = WS_POPUP; ex |= WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST;
            if (o.is_resizable()) style |= WS_THICKFRAME;
            break;
        default:
            style = WS_OVERLAPPEDWINDOW;
            if (!o.is_resizable()) style &= ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
            break;
    }
    style |= WS_CLIPCHILDREN;
    if (o.topmost) ex |= WS_EX_TOPMOST;
    // Taskbar: unowned non-tool windows get a button by default; force or suppress it explicitly.
    if (o.taskbar_button()) ex |= WS_EX_APPWINDOW;
    else if (o.owner == nullptr && o.kind == WindowKind::Normal) ex |= WS_EX_TOOLWINDOW;
    return {style, ex};
}

} // namespace iui::win32
