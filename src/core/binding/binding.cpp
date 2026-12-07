// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/binding/binding.hpp"
#include "iui/core/visual/visual.hpp"

namespace iui {

BindingExpression::BindingExpression(Binding binding,
                                     std::function<std::any()> target_getter,
                                     std::function<void(const std::any&)> target_setter,
                                     std::type_index target_type,
                                     std::type_index source_type)
    : binding_(std::move(binding)), target_getter_(std::move(target_getter)),
      target_setter_(std::move(target_setter)), target_type_(target_type), source_type_(source_type) {
    if (binding_.source && (binding_.mode == BindingMode::OneWay || binding_.mode == BindingMode::TwoWay)) {
        subscription_id_ = binding_.source->property_changed.connect([this](const std::string& prop) {
            if (prop.empty() || binding_.path.empty() || prop == binding_.path) {
                update_target();
            }
        });
    }
    if (binding_.mode != BindingMode::OneWayToSource) {
        update_target();
    }
}

BindingExpression::~BindingExpression() { dispose(); }

void BindingExpression::update_target() {
    if (disposed_ || updating_ || binding_.mode == BindingMode::OneWayToSource) return;
    if (!binding_.getter || !target_setter_) return;
    updating_ = true;
    try {
        std::any v = binding_.getter();
        if (binding_.converter) v = binding_.converter->convert(v, target_type_, binding_.converter_parameter);
        if (!v.has_value()) v = binding_.target_null_value.has_value() ? binding_.target_null_value : binding_.fallback_value;
        if (v.has_value()) target_setter_(v);
    } catch (...) {
        if (binding_.fallback_value.has_value()) target_setter_(binding_.fallback_value);
    }
    updating_ = false;
}

void BindingExpression::update_source() {
    if (disposed_ || updating_ || (binding_.mode != BindingMode::TwoWay && binding_.mode != BindingMode::OneWayToSource)) return;
    if (!target_getter_ || !binding_.setter) return;
    updating_ = true;
    try {
        std::any v = target_getter_();
        if (binding_.converter) v = binding_.converter->convert_back(v, source_type_, binding_.converter_parameter);
        binding_.setter(v);
    } catch (...) {}
    updating_ = false;
}

void BindingExpression::dispose() {
    if (disposed_) return;
    disposed_ = true;
    if (binding_.source && subscription_id_ != 0) {
        binding_.source->property_changed.disconnect(subscription_id_);
        subscription_id_ = 0;
    }
}

std::unique_ptr<BindingExpression> BindingOperations::set_binding(
    Binding binding, std::function<std::any()> target_getter, std::function<void(const std::any&)> target_setter,
    std::type_index target_type, std::type_index source_type) {
    return std::make_unique<BindingExpression>(std::move(binding), std::move(target_getter), std::move(target_setter),
                                               target_type, source_type);
}

std::unique_ptr<BindingExpression> BindingOperations::set_binding(
    Visual& target, const DependencyProperty* property, Binding binding) {
    return std::make_unique<BindingExpression>(
        std::move(binding),
        [&target, property]() -> std::any { return target.get_value(property); },
        [&target, property](const std::any& v) { target.set_value(property, v); },
        property ? property->property_type() : std::type_index(typeid(void)),
        std::type_index(typeid(void)));
}

} // namespace iui
