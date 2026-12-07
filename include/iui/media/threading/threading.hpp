// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <vector>

namespace iui::media {

/// Wait-free hand-off of peak levels from the audio thread to the UI thread.
/// Audio thread: submit(channel, peak) once per block (never allocates, locks or throws).
/// UI thread: collect(channel) each frame; returns the loudest peak since the previous collect.
/// Non-negative IEEE floats order like their bit patterns, so a max can be kept in an int.
class LevelBridge {
public:
    explicit LevelBridge(int channels) : count_(channels), bits_(new std::atomic<std::int32_t>[static_cast<std::size_t>(channels)]) {
        for (int i = 0; i < channels; ++i) bits_[i].store(0, std::memory_order_relaxed);
    }
    int channels() const { return count_; }
    void submit(int channel, float peak) noexcept {
        if (channel < 0 || channel >= count_ || !(peak > 0.f)) return;   // also rejects NaN
        const std::int32_t b = std::bit_cast<std::int32_t>(peak);
        std::int32_t cur = bits_[channel].load(std::memory_order_relaxed);
        while (b > cur && !bits_[channel].compare_exchange_weak(cur, b, std::memory_order_release, std::memory_order_relaxed)) {}
    }
    float collect(int channel) noexcept {
        if (channel < 0 || channel >= count_) return 0.f;
        return std::bit_cast<float>(bits_[channel].exchange(0, std::memory_order_acquire));
    }
private:
    int count_;
    std::unique_ptr<std::atomic<std::int32_t>[]> bits_;
};

/// Lock-free single-producer / single-consumer queue for event data crossing the real-time boundary.
template <class T>
class SpscRing {
public:
    explicit SpscRing(std::size_t capacity_pow2) : buf_(validate_capacity(capacity_pow2)), mask_(capacity_pow2 - 1) {}
    std::size_t capacity() const { return buf_.size(); }
    bool try_write(const T& item) {
        const auto head = head_.load(std::memory_order_relaxed), tail = tail_.load(std::memory_order_acquire);
        if (head - tail >= buf_.size()) return false;
        buf_[head & mask_] = item;
        head_.store(head + 1, std::memory_order_release);
        return true;
    }
    bool try_read(T& out) {
        const auto tail = tail_.load(std::memory_order_relaxed), head = head_.load(std::memory_order_acquire);
        if (tail == head) return false;
        out = buf_[tail & mask_];
        tail_.store(tail + 1, std::memory_order_release);
        return true;
    }
private:
    static std::size_t validate_capacity(std::size_t cap) {
        if (cap < 2 || !std::has_single_bit(cap)) {
            throw std::invalid_argument("SpscRing capacity must be a power of two >= 2.");
        }
        return cap;
    }

    std::vector<T> buf_;
    std::size_t mask_;
    alignas(64) std::atomic<std::size_t> head_{0};
    alignas(64) std::atomic<std::size_t> tail_{0};
};

} // namespace iui::media
