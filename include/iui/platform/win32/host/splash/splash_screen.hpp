// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <chrono>
#include <memory>
#include <string>
#include "iui/core/window/window.hpp"

namespace iui::win32 {

enum class SplashTheme { Draw, Word, Photo };

struct SplashOptions {
    std::string monogram;
    std::string title;
    std::string subtitle;
    std::string version;
    SplashTheme theme = SplashTheme::Draw;
    std::string copyright = "Copyright (c) 2026 Luminiz Technologies Limited";
};

/// Borderless, centered, topmost startup splash screen with generative gradient artwork and progress bar.
class SplashScreen {
public:
    ~SplashScreen();
    SplashScreen(const SplashScreen&) = delete;
    SplashScreen& operator=(const SplashScreen&) = delete;

    static std::unique_ptr<SplashScreen> show(const SplashOptions& options, const std::string& initial_status = "Starting...");
    void set_status(const std::string& status, float progress);
    void finish(int minimum_display_ms = 1100);
    void close();

private:
    class SplashVisual;
    explicit SplashScreen(const SplashOptions& options);
    static void pump();

    std::unique_ptr<Window> window_;
    SplashVisual* visual_ = nullptr;
    std::chrono::steady_clock::time_point started_ = std::chrono::steady_clock::now();
    bool closed_ = false;
};

} // namespace iui::win32
