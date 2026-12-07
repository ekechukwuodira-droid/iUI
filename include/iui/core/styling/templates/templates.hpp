// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <any>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <typeindex>
#include <unordered_map>
#include <vector>
#include "iui/core/base/event.hpp"
#include "iui/core/base/geometry.hpp"
#include "iui/core/property/property.hpp"
#include "iui/core/rendering/drawing/drawing.hpp"
#include "iui/core/styling/theme/theme.hpp"
#include "iui/core/visual/visual.hpp"

namespace iui {

/// Applies a DependencyProperty value or custom applier to a Visual.
struct Setter {
    const DependencyProperty* property = nullptr;
    std::any value;
    std::function<void(Visual&)> custom_apply;

    Setter() = default;
    Setter(const DependencyProperty* p, std::any v) : property(p), value(std::move(v)) {}
    explicit Setter(std::function<void(Visual&)> fn) : custom_apply(std::move(fn)) {}
};

/// Style holding a set of Setters and optional BasedOn parent style.
class Style {
public:
    std::optional<std::type_index> target_type;
    std::shared_ptr<Style> based_on;
    std::vector<Setter> setters;

    bool applies_to(const Visual& v) const;
    void apply(Visual& v) const;
};

class ThemeManager {
public:
    ResourceDictionary resources;
    Event<> theme_changed;

    bool is_dark() const { return dark_; }
    void set_dark(bool v) { if (dark_ != v) { dark_ = v; theme_changed.emit(); } }
    void toggle() { set_dark(!dark_); }

private:
    bool dark_ = false;
};

class ControlTemplate {
public:
    using Builder = std::function<std::unique_ptr<Visual>(Control&)>;
    explicit ControlTemplate(Builder b) : builder_(std::move(b)) {}
    std::unique_ptr<Visual> build(Control& owner) const { return builder_ ? builder_(owner) : nullptr; }

private:
    Builder builder_;
};

class DataTemplate {
public:
    using Builder = std::function<std::unique_ptr<Visual>(const std::any&)>;
    explicit DataTemplate(Builder b) : builder_(std::move(b)) {}
    std::unique_ptr<Visual> build(const std::any& data) const { return builder_ ? builder_(data) : nullptr; }

private:
    Builder builder_;
};

class VisualStateGroup {
public:
    explicit VisualStateGroup(std::string name) : name_(std::move(name)) {}
    const std::string& name() const { return name_; }
    const std::string& current_state() const { return current_state_; }
    Event<> state_changed;

    VisualStateGroup& add(std::string state_name, std::function<void(Visual&)> apply_fn);
    bool apply(Visual& target, const std::string& state_name);

private:
    std::string name_;
    std::unordered_map<std::string, std::function<void(Visual&)>> states_;
    std::string current_state_;
};

class VisualStateManager {
public:
    static void set_groups(Visual& control, std::vector<std::shared_ptr<VisualStateGroup>> groups);
    static bool go_to_state(Visual& control, const std::string& state_name, bool use_transitions = true);
    static std::optional<std::string> get_current_state(const Visual& control, const std::string& group_name = {});
    static void clear(const Visual& control);
};

/// Metadata descriptor mirroring C# TemplatePartAttribute / TemplateVisualStateAttribute.
struct TemplatePartAttribute {
    std::string name;
    std::type_index type = std::type_index(typeid(Visual));
};

struct TemplateVisualStateAttribute {
    std::string group_name;
    std::string state_name;
};

/// Named part lookup for templated controls.
class TemplateManager {
public:
    static void set_part(Control& owner, const std::string& name, Visual* part);
    static Visual* get_part(const Control& owner, const std::string& name);
    template <class T>
    static T* get_part(const Control& owner, const std::string& name) {
        return dynamic_cast<T*>(get_part(owner, name));
    }
    static void clear(const Control& owner);
};

class ThemeResources {
public:
    ResourceDictionary resources;
    explicit ThemeResources(std::shared_ptr<ResourceDictionary> parent = nullptr) {
        if (parent) resources.merged_dictionaries.push_back(std::move(parent));
    }
    std::any get(const std::string& key) const { return resources.find(key); }
    void set(const std::string& key, std::any v) { resources.set(key, std::move(v)); }
};

/// Fluent button state colours used across standard controls & templates.
struct ButtonColors {
    static constexpr Color kRest = 0xFFF7F8FAu;
    static constexpr Color kRestBorder = 0xFFC2C9D1u;
    static constexpr Color kText = 0xFF202124u;
    static constexpr Color kHover = 0xFFE9F0F8u;
    static constexpr Color kHoverBorder = 0xFFA4B1BFu;
    static constexpr Color kPressed = 0xFFCCDFF3u;
    static constexpr Color kPressedBorder = 0xFF5E8FC7u;
    static constexpr Color kChecked = 0xFFDCEAFAu;
    static constexpr Color kCheckedHover = 0xFFCFE2F7u;
    static constexpr Color kCheckedBorder = 0xFF6A9BD1u;
    static constexpr Color kDisabled = 0xFFF1F2F4u;
    static constexpr Color kDisabledBorder = 0xFFD0D5DAu;
    static constexpr Color kDisabledText = 0xFF9AA0A6u;

    struct State {
        Color background = kRest;
        Color border = kRestBorder;
        Color foreground = kText;
    };

    /// The accent (default) button of a dialog: filled with the accent colour, white text.
    static constexpr Color kAccent = 0xFF0067C0u;
    static constexpr Color kAccentHover = 0xFF1975C5u;
    static constexpr Color kAccentPressed = 0xFF00569Fu;
    static State accent_state(bool enabled, bool pressed, bool over) {
        if (!enabled) return {kDisabled, kDisabledBorder, kDisabledText};
        const Color c = pressed ? kAccentPressed : over ? kAccentHover : kAccent;
        return {c, c, 0xFFFFFFFFu};
    }

    static State for_state(bool enabled, bool pressed, bool over, bool is_checked) {
        if (!enabled) return {kDisabled, kDisabledBorder, kDisabledText};
        if (pressed) return {kPressed, kPressedBorder, kText};
        if (is_checked) return {over ? kCheckedHover : kChecked, kCheckedBorder, kText};
        if (over) return {kHover, kHoverBorder, kText};
        return {kRest, kRestBorder, kText};
    }
};

struct FluentTemplates {
    static ControlTemplate default_box_template();
};

} // namespace iui
