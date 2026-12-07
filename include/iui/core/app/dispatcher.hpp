// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <functional>
#include <mutex>
#include <queue>

namespace iui {

/// Marshals work onto the UI thread. post() is thread-safe: it queues the callback and calls the wake-up the
/// platform host supplied (e.g. posting a native message) so its loop calls drain() on the UI thread.
class Dispatcher {
public:
    explicit Dispatcher(std::function<void()> wake = {}) : wake_(std::move(wake)) {}
    void post(std::function<void()> fn);
    /// Runs everything queued so far (and anything it queues) on the calling thread. Returns how many ran.
    std::size_t drain();
    bool has_pending();
private:
    std::mutex mutex_;
    std::queue<std::function<void()>> queue_;
    std::function<void()> wake_;
};

} // namespace iui
