// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/diagnostics/ui_trace.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <mutex>
#include <thread>

namespace iui {

namespace {
struct TraceState {
    bool enabled = false;
    std::FILE* file = nullptr;
    std::mutex mutex;
    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();

    TraceState() {
        try {
            const char* env = std::getenv("IUI_TRACE");
            std::filesystem::path tmp = std::filesystem::temp_directory_path();
            bool flag_file = std::filesystem::exists(tmp / "iUI-trace.on");
            enabled = (env && std::string_view(env) == "1") || flag_file;
            if (!enabled) return;
            auto path = tmp / "iUI-trace.log";
            auto prev = tmp / "iUI-trace.prev.log";
            if (std::filesystem::exists(path)) {
                std::error_code ec;
                std::filesystem::copy_file(path, prev, std::filesystem::copy_options::overwrite_existing, ec);
            }
            file = std::fopen(path.string().c_str(), "wb");
            if (!file) { enabled = false; return; }
            write_line("trace started");
        } catch (...) {
            enabled = false;
            file = nullptr;
        }
    }

    ~TraceState() {
        if (file) std::fclose(file);
    }

    void write_line(std::string_view text) {
        if (!file) return;
        auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        auto tid = std::hash<std::thread::id>{}(std::this_thread::get_id()) & 0xFFFFu;
        std::lock_guard<std::mutex> lock(mutex);
        std::fprintf(file, "%10.1f t%zu %.*s\r\n", ms, static_cast<std::size_t>(tid),
                     static_cast<int>(text.size()), text.data());
        std::fflush(file);
    }
};

TraceState& state() {
    static TraceState s;
    return s;
}
} // namespace

bool UITrace::enabled() { return state().enabled; }
void UITrace::write(std::string_view text) {
    if (!state().enabled) return;
    state().write_line(text);
}

} // namespace iui
