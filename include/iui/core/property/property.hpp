// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// Dependency property system: typed registration, metadata (default, validation, coercion, change callback, inheritance).
#pragma once
#include <any>
#include <functional>
#include <memory>
#include <string>
#include <typeindex>
#include <type_traits>
#include <utility>

namespace iui {

class Visual;
class DependencyProperty;

struct DependencyPropertyChangedEventArgs {
    const DependencyProperty* property = nullptr;
    std::any old_value;
    std::any new_value;
};

struct PropertyMetadata {
    std::any default_value;
    std::function<void(Visual&, const DependencyPropertyChangedEventArgs&)> changed;
    std::function<std::any(Visual&, const std::any&)> coerce;
    std::function<bool(const std::any&)> validate;
    bool inherits = false;
};

class DependencyProperty {
public:
    using EqualsFn = bool(*)(const std::any&, const std::any&);

    const std::string& name() const { return name_; }
    const std::string& owner_name() const { return owner_; }
    std::type_index property_type() const { return type_; }
    const PropertyMetadata& metadata() const { return metadata_; }
    bool is_attached() const { return attached_; }

    bool values_equal(const std::any& a, const std::any& b) const {
        if (!a.has_value() && !b.has_value()) return true;
        if (a.has_value() != b.has_value()) return false;
        return equals_ ? equals_(a, b) : false;
    }

    bool accepts(const std::any& v) const {
        return !v.has_value() || std::type_index(v.type()) == type_;
    }

    DependencyProperty& override_metadata(PropertyMetadata m) {
        metadata_ = std::move(m);
        return *this;
    }

    template <class T>
    static const DependencyProperty* register_property(std::string name, std::string owner, PropertyMetadata metadata = {}) {
        return register_impl<T>(std::move(name), std::move(owner), std::move(metadata), false);
    }

    template <class T>
    static const DependencyProperty* register_attached(std::string name, std::string owner, PropertyMetadata metadata = {}) {
        return register_impl<T>(std::move(name), std::move(owner), std::move(metadata), true);
    }

    static const DependencyProperty* find(const std::string& owner, const std::string& name);

private:
    DependencyProperty(std::string name, std::type_index type, std::string owner,
                       PropertyMetadata metadata, bool attached, EqualsFn eq)
        : name_(std::move(name)), type_(type), owner_(std::move(owner)),
          metadata_(std::move(metadata)), attached_(attached), equals_(eq) {}

    static const DependencyProperty* store_property(std::unique_ptr<DependencyProperty> p);

    template <class T>
    static bool typed_equals(const std::any& a, const std::any& b) {
        const T* pa = std::any_cast<T>(&a);
        const T* pb = std::any_cast<T>(&b);
        if (!pa || !pb) return false;
        if constexpr (requires(const T& x, const T& y) { x == y; }) {
            return *pa == *pb;
        } else {
            return false;
        }
    }

    template <class T>
    static const DependencyProperty* register_impl(std::string name, std::string owner, PropertyMetadata metadata, bool attached) {
        using U = std::decay_t<T>;
        if (!metadata.default_value.has_value()) {
            if constexpr (std::is_default_constructible_v<U>) {
                metadata.default_value = U{};
            }
        }
        auto dp = std::unique_ptr<DependencyProperty>(
            new DependencyProperty(std::move(name), std::type_index(typeid(U)), std::move(owner),
                                   std::move(metadata), attached, &typed_equals<U>));
        return store_property(std::move(dp));
    }

    std::string name_;
    std::type_index type_;
    std::string owner_;
    PropertyMetadata metadata_;
    bool attached_ = false;
    EqualsFn equals_ = nullptr;
};

/// Compile-time typed handle for a registered DependencyProperty.
template <class T>
struct TypedProperty {
    using ValueType = T;
    const DependencyProperty* property = nullptr;

    operator const DependencyProperty*() const { return property; }
    const DependencyProperty* get() const { return property; }

    static TypedProperty<T> register_property(std::string name, std::string owner, T default_val = T{}, bool inherits = false) {
        PropertyMetadata meta;
        meta.default_value = std::move(default_val);
        meta.inherits = inherits;
        return {DependencyProperty::register_property<T>(std::move(name), std::move(owner), std::move(meta))};
    }

    static TypedProperty<T> register_attached(std::string name, std::string owner, T default_val = T{}, bool inherits = false) {
        PropertyMetadata meta;
        meta.default_value = std::move(default_val);
        meta.inherits = inherits;
        return {DependencyProperty::register_attached<T>(std::move(name), std::move(owner), std::move(meta))};
    }
};

} // namespace iui
