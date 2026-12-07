// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// Idiomatic C++20 data binding: ObservableObject / INotifyPropertyChanged, ValueConverter, OneTime/OneWay/TwoWay bindings.
#pragma once
#include <any>
#include <functional>
#include <memory>
#include <string>
#include <typeindex>
#include "iui/core/base/event.hpp"
#include "iui/core/property/property.hpp"

namespace iui {

enum class BindingMode { OneTime, OneWay, TwoWay, OneWayToSource };

/// Mix-in for view-models that notify bound views when named properties change.
class INotifyPropertyChanged {
public:
    virtual ~INotifyPropertyChanged() = default;
    Event<const std::string&> property_changed;

protected:
    void notify_property_changed(const std::string& name) { property_changed.emit(name); }
};

class IValueConverter {
public:
    virtual ~IValueConverter() = default;
    virtual std::any convert(const std::any& value, std::type_index target_type, const std::any& parameter) const = 0;
    virtual std::any convert_back(const std::any& value, std::type_index source_type, const std::any& parameter) const = 0;
};

struct Binding {
    std::string path;
    INotifyPropertyChanged* source = nullptr;
    std::function<std::any()> getter;
    std::function<void(const std::any&)> setter;
    BindingMode mode = BindingMode::OneWay;
    std::shared_ptr<IValueConverter> converter;
    std::any converter_parameter;
    std::any fallback_value;
    std::any target_null_value;
};

/// Live connection between a source property and a target getter/setter or Visual DependencyProperty.
class BindingExpression {
public:
    BindingExpression(Binding binding,
                      std::function<std::any()> target_getter,
                      std::function<void(const std::any&)> target_setter,
                      std::type_index target_type = std::type_index(typeid(void)),
                      std::type_index source_type = std::type_index(typeid(void)));
    ~BindingExpression();
    BindingExpression(const BindingExpression&) = delete;
    BindingExpression& operator=(const BindingExpression&) = delete;

    void update_target();
    void update_source();
    void dispose();

private:
    Binding binding_;
    std::function<std::any()> target_getter_;
    std::function<void(const std::any&)> target_setter_;
    std::type_index target_type_;
    std::type_index source_type_;
    int subscription_id_ = 0;
    bool updating_ = false;
    bool disposed_ = false;
};

class BindingOperations {
public:
    static std::unique_ptr<BindingExpression> set_binding(
        Binding binding,
        std::function<std::any()> target_getter,
        std::function<void(const std::any&)> target_setter,
        std::type_index target_type = std::type_index(typeid(void)),
        std::type_index source_type = std::type_index(typeid(void)));

    static std::unique_ptr<BindingExpression> set_binding(
        Visual& target, const DependencyProperty* property, Binding binding);
};

} // namespace iui
