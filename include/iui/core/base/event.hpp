// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <algorithm>
#include <functional>
#include <utility>
#include <vector>

namespace iui {

/// Minimal multicast event. Handlers may connect or disconnect while an event is being raised.
template <class... A>
class Event {
public:
    using Fn = std::function<void(A...)>;
    int connect(Fn f) { handlers_.emplace_back(next_, std::move(f)); return next_++; }
    void disconnect(int id) {
        handlers_.erase(std::remove_if(handlers_.begin(), handlers_.end(), [id](auto& h) { return h.first == id; }), handlers_.end());
    }
    void emit(A... a) const {
        auto copy = handlers_;
        for (auto& h : copy) h.second(a...);
    }
    bool empty() const { return handlers_.empty(); }
private:
    std::vector<std::pair<int, Fn>> handlers_;
    int next_ = 1;
};

} // namespace iui
