// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <unordered_map>
#include <vector>
#include "iui/core/base/geometry.hpp"
#include "iui/core/input/routing/input.hpp"
#include "iui/core/input/types/input_types.hpp"
#include "iui/core/visual/visual.hpp"

namespace iui {

/// Keyboard focus traversal in tab-index and visual-tree order.
class KeyboardNavigation {
public:
    static bool move_focus(Visual& root, Visual* current, bool forward = true);
    static bool focus(Visual& root, Visual* target);
};

/// Alt+key access key registry (invokes Control::invoke_access_key).
class AccessKeyManager {
public:
    static void register_key(char key, Control* target);
    static void unregister_target(Control* target);
    static bool invoke(char key);
    static void clear();
};

/// Framework-level focus traversal helpers.
class FocusNavigation {
public:
    static Visual* find_next(Visual& root, Visual* current, bool forward = true);
    static bool move(FocusManager& manager, Visual& root, Visual* current, bool forward = true);
};

struct PointerDeviceState {
    Point position{};
    PointerButton buttons = PointerButton::None;
    Visual* over = nullptr;
};

class PointerManager {
public:
    PointerDeviceState mouse;
    MouseCapture capture;

    Visual* hit_test(Visual& root, Point position);
    bool press(Visual& root, PointerEventArgs& args);
};

} // namespace iui
