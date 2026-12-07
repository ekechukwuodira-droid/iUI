// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <any>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#include "iui/core/base/event.hpp"
#include "iui/core/base/geometry.hpp"
#include "iui/core/property/property.hpp"

namespace iui {

class Visual;

/// Hierarchical string-keyed resource dictionary with merged dictionaries.
class ResourceDictionary {
public:
    std::vector<std::shared_ptr<ResourceDictionary>> merged_dictionaries;

    void set(const std::string& key, std::any value) { values_[key] = std::move(value); }
    bool remove(const std::string& key) { return values_.erase(key) > 0; }
    bool contains(const std::string& key) const { return find(key).has_value(); }

    std::any find(const std::string& key) const {
        auto it = values_.find(key);
        if (it != values_.end()) return it->second;
        for (auto rit = merged_dictionaries.rbegin(); rit != merged_dictionaries.rend(); ++rit) {
            if (*rit) {
                auto found = (*rit)->find(key);
                if (found.has_value()) return found;
            }
        }
        return {};
    }

    template <class T>
    T find_or(const std::string& key, T fallback = T{}) const {
        auto v = find(key);
        if (const T* p = std::any_cast<T>(&v)) return *p;
        return fallback;
    }

    const std::unordered_map<std::string, std::any>& local_values() const { return values_; }

private:
    std::unordered_map<std::string, std::any> values_;
};

/// Application-wide theme resource host with change notification.
class ThemeResourceHost {
public:
    ResourceDictionary resources;
    Event<> resources_changed;

    void set(const std::string& key, std::any value) {
        resources.set(key, std::move(value));
        resources_changed.emit();
    }
    bool remove(const std::string& key) {
        if (!resources.remove(key)) return false;
        resources_changed.emit();
        return true;
    }
    std::any find(const std::string& key) const { return resources.find(key); }
};

/// RAII subscription observing a ThemeResourceHost and invalidating a Visual on change.
class ThemeResource {
public:
    class Subscription {
    public:
        Subscription() = default;
        Subscription(ThemeResourceHost* host, int id) : host_(host), id_(id) {}
        ~Subscription() { dispose(); }
        Subscription(const Subscription&) = delete;
        Subscription& operator=(const Subscription&) = delete;
        Subscription(Subscription&& o) noexcept : host_(o.host_), id_(o.id_) { o.host_ = nullptr; o.id_ = 0; }
        Subscription& operator=(Subscription&& o) noexcept {
            if (this != &o) { dispose(); host_ = o.host_; id_ = o.id_; o.host_ = nullptr; o.id_ = 0; }
            return *this;
        }
        void dispose() {
            if (host_ && id_ != 0) { host_->resources_changed.disconnect(id_); id_ = 0; host_ = nullptr; }
        }
    private:
        ThemeResourceHost* host_ = nullptr;
        int id_ = 0;
    };

    static Subscription observe(ThemeResourceHost& host, Visual& visual, std::function<void()> refresh);
};

enum class ThemeVariant { Light, Dark, HighContrast };
enum class DensityMode { Compact, Normal, Comfortable };

class ThemeProfile {
public:
    ThemeVariant variant = ThemeVariant::Light;
    DensityMode density = DensityMode::Normal;
    Color accent = 0xFF0078D4u;
    std::string font_family = "Segoe UI";
    float base_font_size = 14.f;
    ResourceDictionary resources;

    ThemeProfile();
    ThemeProfile clone() const;
    void normalize();
};

class ThemeService {
public:
    ThemeService() { current_.normalize(); }
    const ThemeProfile& current() const { return current_; }

    Event<> theme_changed;
    Event<> density_changed;

    void apply(ThemeProfile profile);
    void set_variant(ThemeVariant variant);
    void set_density(DensityMode density);
    void set_accent(Color accent);
    void apply_to(Visual& root) const;

private:
    ThemeProfile current_;
};

struct SystemThemes {
    static ThemeProfile light();
    static ThemeProfile dark();
    static ThemeProfile high_contrast();
};

/// Palette & metrics shared by domain-neutral pro shell controls (toolbox, status bar, property bar, docking).
struct ProTheme {
    static inline Color panel = 0xFFF3F4F6u;
    static inline Color panel_dark = 0xFFE6E8EBu;
    static inline Color border = 0xFFD2D7DDu;
    static inline Color text = 0xFF202124u;
    static inline Color subtle_text = 0xFF5F6670u;
    static inline Color accent = 0xFF0067C0u;
    static inline Color accent_light = 0xFFD6E9F9u;
    static inline Color hover = 0xFFE1E9F2u;
    static inline Color white = 0xFFFFFFFFu;
    static constexpr float kRadius = 3.f;
    static inline float icon_size = 18.f;
};

} // namespace iui
