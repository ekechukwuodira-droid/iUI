// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/property/property.hpp"
#include <mutex>
#include <unordered_map>
#include <vector>

namespace iui {

namespace {
struct PropertyRegistry {
    std::mutex mutex;
    std::vector<std::unique_ptr<DependencyProperty>> owned;
    std::unordered_map<std::string, const DependencyProperty*> by_key;
};

PropertyRegistry& registry() {
    static PropertyRegistry r;
    return r;
}
} // namespace

const DependencyProperty* DependencyProperty::store_property(std::unique_ptr<DependencyProperty> p) {
    auto& r = registry();
    std::lock_guard<std::mutex> lock(r.mutex);
    std::string key = p->owner_name() + "." + p->name();
    auto it = r.by_key.find(key);
    if (it != r.by_key.end()) return it->second;
    const DependencyProperty* raw = p.get();
    r.by_key.emplace(std::move(key), raw);
    r.owned.push_back(std::move(p));
    return raw;
}

const DependencyProperty* DependencyProperty::find(const std::string& owner, const std::string& name) {
    auto& r = registry();
    std::lock_guard<std::mutex> lock(r.mutex);
    auto it = r.by_key.find(owner + "." + name);
    return it != r.by_key.end() ? it->second : nullptr;
}

} // namespace iui
