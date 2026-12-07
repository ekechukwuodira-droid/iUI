// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <any>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "iui/core/animation/timeline/timeline.hpp"
#include "iui/core/base/event.hpp"
#include "iui/core/base/geometry.hpp"
#include "iui/core/controls/basic/basic.hpp"
#include "iui/core/input/routing/input.hpp"
#include "iui/core/property/property.hpp"
#include "iui/core/window/window.hpp"

namespace iui {

enum class OverlayDismissMode { None, OutsidePointerDown, Escape, AnyPointerDown };

/// Top-most overlay layer hosting popups, flyouts, tooltips and inline dialogs without stealing hits from content underneath.
class OverlayLayer final : public Visual {
public:
    OverlayLayer();

    void show(Visual* visual, Point placement, int z_index = 0);
    void hide(Visual* visual);
    void move(Visual* visual, Point placement);
    Point placement_of(const Visual* visual) const;
    bool contains(const Visual* visual) const;

    Visual* hit_test_overlays(Point p);
    /// A press at p: popups that close on an outside press (and any-press ones) close, unless the press is on them
    /// or on what they belong to (pressing a dropdown's own box toggles it instead).
    void dismiss_for_press(Point p);
    void render(DrawingContext& dc) override;

protected:
    void arrange_core(const Rect& r) override;

private:
    struct Entry {
        Visual* visual = nullptr;
        Point placement{};
        int z_index = 0;
    };
    std::vector<Entry> entries_;
};

class OverlayManager {
public:
    static OverlayLayer* get_or_create(Visual& root);
    static Visual* find_root(Visual* v);
};

class Popup : public ContentControl {
public:
    Popup() = default;
    ~Popup() override { hide(); }

    bool is_open() const { return open_; }
    Point placement{};
    PlacementMode placement_mode = PlacementMode::Bottom;
    Visual* placement_target = nullptr;
    Visual* owner = nullptr;
    OverlayDismissMode dismiss_mode = OverlayDismissMode::Escape;

    Event<> opened;
    Event<> closed;

    void show();
    void hide();
    void toggle() { if (open_) hide(); else show(); }
    Point resolve_placement() const;
    void on_escape() { if (dismiss_mode == OverlayDismissMode::Escape) hide(); }

    void render(DrawingContext& dc) override;

private:
    bool open_ = false;
    OverlayLayer* active_layer_ = nullptr;
};

class Flyout : public Popup {};

/// Inline overlay window base class for Dialog / ContentDialog.
class WindowLike : public ContentControl {
public:
    WindowLike() = default;
    ~WindowLike() override { close(); }

    Visual* owner = nullptr;
    bool is_open() const { return open_; }
    OverlayDismissMode dismiss_mode = OverlayDismissMode::Escape;
    Event<> closed;

    virtual void show();
    virtual void close();

private:
    bool open_ = false;
    OverlayLayer* active_layer_ = nullptr;
};

/// Interface implemented by composite controls (toolbox, swatches, tabs) to provide per-item tooltip text.
class IToolTipProvider {
public:
    virtual ~IToolTipProvider() = default;
    virtual std::optional<std::string> tooltip_at(Point position) const = 0;
};

class ToolTipService {
public:
    static const TypedProperty<std::string>& tip_property();
    static void set_tooltip(Visual& v, std::string value);
    static std::string get_tooltip(const Visual& v);
};

class ToolTip final : public Popup {
public:
    std::string tip;
    void show_for(Visual& target) { placement_target = &target; show(); }
    void render(DrawingContext& dc) override;
};

/// Hover tooltip presenter showing delayed tooltips in an OverlayLayer.
class ToolTipPresenter final : public Control {
public:
    static constexpr float kFontSize = 12.f;
    static constexpr float kPadding = 6.f;
    static constexpr float kMaxWidth = 420.f;

    explicit ToolTipPresenter(std::function<OverlayLayer*()> layer_provider);
    ~ToolTipPresenter() override { hide(); }

    int initial_delay_ms = 550;
    int reshow_delay_ms = 60;
    int auto_hide_delay_ms = 9000;
    bool is_active = true;

    bool is_showing() const { return shown_; }
    std::optional<std::string> text() const;
    const std::optional<std::string>& pending_text() const { return pending_; }

    static std::optional<std::string> resolve(Visual* hit, Point position);

    void on_pointer_moved(Visual* hit, Point position, PointerButtons buttons);
    void on_pointer_activity_dismiss(bool left_window = false);
    void show_now();
    void hide();

    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;

private:
    void hide_impl(bool keep_timer_state);
    Point place_for(OverlayLayer& layer) const;
    static std::vector<std::string> wrap_text(const std::string& text);

    std::function<OverlayLayer*()> layer_provider_;
    UITimer timer_;
    std::optional<std::string> pending_;
    std::optional<std::string> suppressed_;
    Point pointer_{};
    bool shown_ = false;
    std::vector<std::string> lines_;
    OverlayLayer* active_layer_ = nullptr;
};

enum class InfoBarSeverity { Informational, Success, Warning, Error };

class InfoBar final : public ContentControl {
public:
    std::string title;
    std::string message;
    InfoBarSeverity severity = InfoBarSeverity::Informational;
    bool is_open = true;
    Event<> closed;

    void close();
    void render(DrawingContext& dc) override;

protected:
    Size measure_core(Size available) override;
};

class TeachingTip final : public Popup {
public:
    std::string title;
    std::string subtitle;
    bool is_light_dismiss_enabled = true;

    void render(DrawingContext& dc) override;
};

} // namespace iui
