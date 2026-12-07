// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/app/dispatcher.hpp"

namespace iui {

void Dispatcher::post(std::function<void()> fn) {
    { std::lock_guard<std::mutex> l(mutex_); queue_.push(std::move(fn)); }
    if (wake_) wake_();
}
std::size_t Dispatcher::drain() {
    std::size_t n = 0;
    for (;;) {
        std::function<void()> fn;
        { std::lock_guard<std::mutex> l(mutex_); if (queue_.empty()) break; fn = std::move(queue_.front()); queue_.pop(); }
        fn();
        ++n;
    }
    return n;
}
bool Dispatcher::has_pending() { std::lock_guard<std::mutex> l(mutex_); return !queue_.empty(); }

} // namespace iui
