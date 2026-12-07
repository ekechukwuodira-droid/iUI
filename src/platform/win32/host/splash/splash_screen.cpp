// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/platform/win32/host/splash/splash_screen.hpp"
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <sstream>
#include <thread>
#include "iui/core/rendering/drawing/drawing.hpp"
#include "iui/core/visual/visual.hpp"

namespace iui::win32 {

namespace {
std::string rect_path(float x, float y, float w, float h) {
    return PathData().rectangle({x, y, w, h}).str();
}
std::string circle_path(float cx, float cy, float r) {
    return PathData().ellipse(cx, cy, r, r).str();
}
std::string grad_str(char kind, float x0, float y0, float x1, float y1,
                     std::initializer_list<std::pair<float, const char*>> stops) {
    char hdr[128];
    std::snprintf(hdr, sizeof hdr, "%c %.3f %.3f %.3f %.3f 1 0 0 1 0 0 %zu",
                  kind, x0, y0, x1, y1, stops.size());
    std::string out(hdr);
    for (auto [p, hex] : stops) {
        char buf[32];
        std::snprintf(buf, sizeof buf, " %.3f %s", p, hex);
        out += buf;
    }
    return out;
}
std::string hex8(Color c) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "%08X", static_cast<unsigned>(c));
    return buf;
}
} // namespace

class SplashScreen::SplashVisual final : public Control {
public:
    explicit SplashVisual(SplashOptions opt) : opt_(std::move(opt)) {}
    std::string status = "Starting...";
    float progress = 0.1f;

    void render(DrawingContext& dc) override {
        float w = bounds().width > 0 ? bounds().width : 640.f;
        float h = bounds().height > 0 ? bounds().height : 400.f;
        std::string full = rect_path(0, 0, w, h);

        Color badge_bg = 0xFF330000u, badge_border = 0xFFFF9A00u, accent1 = 0xFFFF9A00u, accent2 = 0xFFFF3D68u;
        switch (opt_.theme) {
            case SplashTheme::Draw:
                badge_bg = 0xFF330000u; badge_border = 0xFFFF9A00u; accent1 = 0xFFFF9A00u; accent2 = 0xFFFF3D68u;
                dc.fill_path_gradient(full, grad_str('L', 0, 0, w, h, {{0.f, "FF14071C"}, {0.55f, "FF260B2E"}, {1.f, "FF1A0918"}}), 0xFF1A0918u);
                dc.fill_path_gradient(circle_path(470, 145, 230), grad_str('R', 470, 145, 700, 145, {{0.f, "CCFF6B00"}, {0.45f, "55FF2E63"}, {1.f, "001A0918"}}), 0);
                dc.fill_path_gradient("M 260 400 C 330 250 410 110 640 40 L 640 165 C 470 210 405 300 355 400 Z",
                                      grad_str('L', 280, 400, 640, 40, {{0.f, "CCFF9A00"}, {0.5f, "DDFF3D68"}, {1.f, "BB9B51E0"}}), 0xAAFF6B00u);
                dc.stroke_path(circle_path(472, 162, 74), 0x44FFD166u, {}, 1.2f);
                dc.fill_path(circle_path(472, 162, 5.5f), 0xFFFFD166u);
                break;
            case SplashTheme::Word:
                badge_bg = 0xFF001E36u; badge_border = 0xFF00B4FFu; accent1 = 0xFF00B4FFu; accent2 = 0xFF00E6B8u;
                dc.fill_path_gradient(full, grad_str('L', 0, 0, w, h, {{0.f, "FF050F22"}, {0.55f, "FF0A2142"}, {1.f, "FF07172E"}}), 0xFF07172Eu);
                dc.fill_path_gradient(circle_path(485, 130, 235), grad_str('R', 485, 130, 720, 130, {{0.f, "CC00B4FF"}, {0.5f, "444F46E5"}, {1.f, "00050F22"}}), 0);
                dc.fill_path_gradient("M 270 400 C 350 265 445 140 640 55 L 640 190 C 485 245 420 320 375 400 Z",
                                      grad_str('L', 270, 400, 640, 55, {{0.f, "CC00E6B8"}, {0.5f, "DD00B4FF"}, {1.f, "BB4F46E5"}}), 0xAA00B4FFu);
                dc.stroke_path(circle_path(480, 195, 92), 0x4400E6B8u, {}, 1.2f);
                dc.fill_path(circle_path(480, 195, 5.f), 0xFF00E6B8u);
                break;
            case SplashTheme::Photo:
                badge_bg = 0xFF001E36u; badge_border = 0xFF31A8FFu; accent1 = 0xFF31A8FFu; accent2 = 0xFFE040FBu;
                dc.fill_path_gradient(full, grad_str('L', 0, 0, w, h, {{0.f, "FF05091A"}, {0.55f, "FF11183A"}, {1.f, "FF160B2E"}}), 0xFF0B1028u);
                dc.fill_path_gradient(circle_path(475, 165, 240), grad_str('R', 475, 165, 715, 165, {{0.f, "CC31A8FF"}, {0.45f, "66E040FB"}, {1.f, "0005091A"}}), 0);
                dc.stroke_path(circle_path(488, 178, 62), 0x8831A8FFu, {}, 1.8f);
                dc.stroke_path(circle_path(488, 178, 96), 0x55E040FBu, {}, 1.3f);
                break;
        }

        dc.fill_path_gradient(rect_path(0, 0, 340, h), grad_str('L', 0, 0, 340, 0, {{0.f, "DD05070E"}, {0.72f, "8805070E"}, {1.f, "0005070E"}}), 0x8805070Eu);

        constexpr float lx = 38.f, ty = 42.f;
        Rect badge{lx, ty, 54.f, 54.f};
        dc.fill_rect(badge, badge_bg, 1.f, 12.f);
        dc.stroke_rect(badge, badge_border, 2.2f, 12.f);
        dc.text_in_box(badge, opt_.monogram, badge_border, 25.f, 0.f, true, 700.f);

        dc.text({lx, ty + 76.f, 300.f, 44.f}, opt_.title, 0xFFFFFFFFu, 34.f, 700.f);
        dc.text({lx, ty + 122.f, 310.f, 24.f}, opt_.subtitle, 0xD0E2E8F0u, 13.5f, 400.f);

        Rect pill{lx, ty + 158.f, 168.f, 24.f};
        dc.fill_rect(pill, 0x22FFFFFFu, 1.f, 12.f);
        dc.stroke_rect(pill, 0x35FFFFFFu, 1.f, 12.f);
        dc.text_in_box(pill, opt_.version, 0xE8F1F5F9u, 11.f, 0.f, true, 600.f);

        float bar_y = h - 66.f;
        dc.text({lx, bar_y - 22.f, 380.f, 18.f}, status, 0xCCCBD5E1u, 11.5f, 400.f);
        float bar_w = w - lx * 2.f;
        dc.fill_rect({lx, bar_y, bar_w, 4.f}, 0x28FFFFFFu, 1.f, 2.f);
        float fill_w = std::max(12.f, bar_w * progress);
        std::string a1 = hex8(accent1), a2 = hex8(accent2);
        dc.fill_path_gradient(rect_path(lx, bar_y, fill_w, 4.f),
                              grad_str('L', lx, bar_y, lx + bar_w, bar_y, {{0.f, a1.c_str()}, {1.f, a2.c_str()}}), accent1);

        if (!opt_.copyright.empty())
            dc.text({lx, h - 38.f, 420.f, 18.f}, opt_.copyright, 0x8094A3B8u, 10.5f, 400.f);
        dc.stroke_rect({0.5f, 0.5f, w - 1.f, h - 1.f}, 0x38FFFFFFu, 1.f);
    }

protected:
    Size measure_core(Size) override { return {640.f, 400.f}; }

private:
    SplashOptions opt_;
};

SplashScreen::SplashScreen(const SplashOptions& options) {
    WindowOptions wo;
    wo.kind = WindowKind::Popup;
    wo.startup_location = WindowStartupLocation::CenterScreen;
    wo.topmost = true;
    wo.light_dismiss = false;
    wo.show_in_taskbar = false;
    wo.resizable = false;
    window_ = std::make_unique<Window>(options.title, 640, 400, wo);
    auto vis = std::make_unique<SplashVisual>(options);
    visual_ = vis.get();
    window_->set_content(std::move(vis));
    window_->closed.connect([this] { closed_ = true; });
}

SplashScreen::~SplashScreen() { close(); }

std::unique_ptr<SplashScreen> SplashScreen::show(const SplashOptions& options, const std::string& initial_status) {
    auto s = std::unique_ptr<SplashScreen>(new SplashScreen(options));
    s->visual_->status = initial_status;
    s->visual_->progress = 0.08f;
    try {
        s->window_->show();
        pump();
    } catch (...) {}
    return s;
}

void SplashScreen::set_status(const std::string& status, float progress) {
    if (closed_) return;
    visual_->status = status;
    visual_->progress = std::clamp(progress, 0.f, 1.f);
    visual_->invalidate_render();
    pump();
}

void SplashScreen::finish(int minimum_display_ms) {
    if (closed_) return;
    set_status("Ready", 1.f);
    while (!closed_) {
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started_).count();
        if (elapsed >= minimum_display_ms) break;
        pump();
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    close();
}

void SplashScreen::close() {
    if (closed_) return;
    closed_ = true;
    try { if (window_) window_->close(); } catch (...) {}
}

void SplashScreen::pump() {
    MSG m{};
    while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
}

} // namespace iui::win32
