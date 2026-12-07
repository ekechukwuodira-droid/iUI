// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/styling/theme/theme.hpp"
#include "iui/core/visual/visual.hpp"

namespace iui {

ThemeResource::Subscription ThemeResource::observe(ThemeResourceHost& host, Visual& visual, std::function<void()> refresh) {
    if (refresh) refresh();
    int id = host.resources_changed.connect([&visual, fn = std::move(refresh)] {
        if (fn) fn();
        visual.invalidate_render();
    });
    return Subscription(&host, id);
}

ThemeProfile::ThemeProfile() { normalize(); }

ThemeProfile ThemeProfile::clone() const {
    ThemeProfile copy;
    copy.variant = variant;
    copy.density = density;
    copy.accent = accent;
    copy.font_family = font_family;
    copy.base_font_size = base_font_size;
    copy.normalize();
    return copy;
}

void ThemeProfile::normalize() {
    bool dark = variant == ThemeVariant::Dark;
    bool high = variant == ThemeVariant::HighContrast;
    resources.set("SystemControlForegroundBaseHighBrush",
                  static_cast<Color>(high ? 0xFFFFFFFFu : (dark ? 0xFFF2F2F2u : 0xFF1A1A1Au)));
    resources.set("SystemControlBackgroundAltHighBrush",
                  static_cast<Color>(high ? 0xFF000000u : (dark ? 0xFF202020u : 0xFFFFFFFFu)));
    resources.set("SystemAccentColor", accent);
    resources.set("ControlCornerRadius", density == DensityMode::Compact ? 2.f : (density == DensityMode::Comfortable ? 6.f : 4.f));
    resources.set("ControlSpacing", density == DensityMode::Compact ? 4.f : (density == DensityMode::Comfortable ? 12.f : 8.f));
    resources.set("ControlMinHeight", density == DensityMode::Compact ? 28.f : (density == DensityMode::Comfortable ? 36.f : 32.f));
}

void ThemeService::apply(ThemeProfile profile) {
    bool d_changed = current_.density != profile.density;
    profile.normalize();
    current_ = std::move(profile);
    theme_changed.emit();
    if (d_changed) density_changed.emit();
}

void ThemeService::set_variant(ThemeVariant variant) {
    auto next = current_.clone();
    next.variant = variant;
    apply(std::move(next));
}

void ThemeService::set_density(DensityMode density) {
    auto next = current_.clone();
    next.density = density;
    apply(std::move(next));
}

void ThemeService::set_accent(Color accent) {
    auto next = current_.clone();
    next.accent = accent;
    apply(std::move(next));
}

void ThemeService::apply_to(Visual& root) const {
    Color fg = current_.resources.find_or<Color>("SystemControlForegroundBaseHighBrush", 0xFF1A1A1Au);
    root.set_value(Visual::foreground_property(), fg);
    root.set_value(Visual::font_family_property(), current_.font_family);
    root.set_value(Visual::font_size_property(), current_.base_font_size);
    root.invalidate_render();
}

ThemeProfile SystemThemes::light() {
    ThemeProfile p;
    p.variant = ThemeVariant::Light;
    p.normalize();
    return p;
}

ThemeProfile SystemThemes::dark() {
    ThemeProfile p;
    p.variant = ThemeVariant::Dark;
    p.normalize();
    return p;
}

ThemeProfile SystemThemes::high_contrast() {
    ThemeProfile p;
    p.variant = ThemeVariant::HighContrast;
    p.accent = 0xFFFFFF00u;
    p.normalize();
    return p;
}

} // namespace iui
