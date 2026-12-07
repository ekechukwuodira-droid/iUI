// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <memory>
#include <typeindex>
#include <unordered_map>

namespace iui {

/// Lightweight type-keyed service container (matches C# ServiceProvider).
class ServiceProvider {
public:
    template <class T>
    void add(std::shared_ptr<T> service) {
        items_[std::type_index(typeid(T))] = std::move(service);
    }

    template <class T>
    std::shared_ptr<T> get() const {
        auto it = items_.find(std::type_index(typeid(T)));
        if (it == items_.end()) return nullptr;
        return std::static_pointer_cast<T>(it->second);
    }

    template <class T>
    bool has() const {
        return items_.count(std::type_index(typeid(T))) > 0;
    }

    template <class T>
    void remove() {
        items_.erase(std::type_index(typeid(T)));
    }

    void clear() { items_.clear(); }

private:
    std::unordered_map<std::type_index, std::shared_ptr<void>> items_;
};

} // namespace iui
