// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include <random>
#include <thread>
#include "check.hpp"
#include "iui/core/window/window.hpp"
#include "iui/media/audio/audio.hpp"
#include "iui/media/transport/transport.hpp"
#include "iui/media/video/video.hpp"

using namespace iui;
using namespace iui::media;

static PointerEventArgs ptr(float x, float y, PointerButton b = PointerButton::Left, std::int64_t t = 0) {
    PointerEventArgs e; e.position = {x, y}; e.button = b; e.timestamp_ms = t; return e;
}

/// Hosts one widget filling a window so input and rendering go through the real pipeline.
template <class W>
struct Harness {
    Window window{"h", 300, 200};
    W* widget;
    template <class... A> explicit Harness(float w, float h, A&&... a) {
        auto p = std::make_unique<W>(std::forward<A>(a)...);
        widget = p.get();
        widget->set_width(w); widget->set_height(h);
        auto panel = std::make_unique<StackPanel>();
        panel->add_child(std::move(p));
        window.set_content(std::move(panel));
        window.update_layout();
    }
};

static void timecode() {
    auto df = FrameRate::f2997_drop();
    CHECK_EQ(Timecode::format(df.frames_to_seconds(1800), df), std::string("00:01:00;02"), "drop-frame skips frames at the minute");
    CHECK_EQ(Timecode::format(df.frames_to_seconds(17982), df), std::string("00:10:00;00"), "drop-frame is exact at ten minutes");
    CHECK_EQ(Timecode::format(df.frames_to_seconds(107892), df), std::string("01:00:00;00"), "one hour of drop-frame");
    CHECK_EQ(Timecode::format(90.0, FrameRate::f25()), std::string("00:01:30:00"), "25 fps non-drop");
    CHECK_EQ(Timecode::format_clock(65.0), std::string("1:05"), "clock minutes");
    CHECK_EQ(Timecode::format_clock(3661.5, 3), std::string("1:01:01.500"), "clock hours with decimals");
    CHECK_EQ(Timecode::format_clock(-2.0), std::string("-0:02"), "negative clock");
}

static void viewport_and_clock() {
    TimeViewport vp;
    vp.set_view_width(1000);
    vp.scroll_to(10);
    const double before = vp.x_to_time(400);
    vp.zoom_at(2.0, 400);
    CHECK_NEAR(vp.x_to_time(400), before, 1e-6, "zoom keeps the anchor time fixed");
    vp.set_scroll_limits(0, 60);
    vp.scroll_to(-5);
    CHECK(vp.start() == 0, "scroll clamps at the start");
    vp.scroll_to(1000);
    CHECK(vp.end() <= 60 + 1e-9, "scroll clamps at the end");
    vp.set_scale(100, 0);
    vp.set_snap_points({5, 1, 3});
    CHECK(vp.snap(3.05) == 3.0, "snaps to a nearby point");
    CHECK(vp.snap(3.5) == 3.5, "leaves distant times alone");
    vp.fit_range(10, 20);
    CHECK(vp.start() <= 10 && vp.end() >= 20, "fit range shows the whole range");
    int changes = 0;
    vp.changed.connect([&] { ++changes; });
    vp.zoom_at(1.0, 0);
    CHECK_EQ(changes, 0, "a no-op zoom does not raise changed");

    std::int64_t now = 0;
    PlaybackClock clock([&] { return now; }, 1000);
    clock.report(10.0, true);
    now = 500;
    CHECK_NEAR(clock.position(), 10.5, 1e-9, "the playhead interpolates between reports");
    clock.report(20.0, true);
    CHECK_NEAR(clock.position(), 20.0, 1e-9, "a large error snaps");
    int subs = 0;
    CHECK(TimeRuler::choose_major_step(100, 90, subs) == 1.0 && subs == 5, "ruler step for 100 px/s");
}

static void peak_pyramid() {
    std::mt19937 rng(7);
    std::uniform_real_distribution<float> dist(-1.f, 1.f);
    for (int length : {6400, 6437, 64 * 129 + 5}) {
        std::vector<float> data(static_cast<std::size_t>(length));
        for (auto& s : data) s = dist(rng);
        PeakPyramid p;
        for (int i = 0; i < length; i += 333) p.append(data.data() + i, static_cast<std::size_t>(std::min(333, length - i)));   // chunked, like a recording
        p.complete();
        for (int bucket : {64, 128, 256, 512}) {
            const int cols = length / bucket;
            if (cols == 0) continue;
            std::vector<float> mins(static_cast<std::size_t>(cols)), maxs(static_cast<std::size_t>(cols));
            p.get_peaks(0, static_cast<long long>(cols) * bucket, mins.data(), maxs.data(), cols);
            bool ok = true;
            for (int c = 0; c < cols && ok; ++c) {
                const auto first = data.begin() + c * bucket;
                ok = mins[static_cast<std::size_t>(c)] == *std::min_element(first, first + bucket) && maxs[static_cast<std::size_t>(c)] == *std::max_element(first, first + bucket);
            }
            CHECK(ok, "aligned pyramid queries match brute force");
        }
    }
    std::vector<float> tail(64 * 5 + 10, 0.f);
    tail.back() = 0.9f;
    PeakPyramid p;
    p.append(tail.data(), tail.size());
    p.complete();
    float mn = 0, mx = 0;
    p.get_peaks(0, static_cast<long long>(tail.size()), &mn, &mx, 1);
    CHECK(mx == 0.9f, "a whole-stream query includes the partial tail");

    std::vector<float> data(1000, 0.f);
    data[500] = 0.75f;
    MemoryWaveformSource src({data}, 48000);
    std::vector<float> mins(10), maxs(10);
    src.get_peaks(0, 490, 510, mins.data(), maxs.data(), 10);
    CHECK(maxs[5] == 0.75f, "fine zoom scans raw samples");
}

static void meter_and_bridge() {
    MeterBallistics m;
    m.release_db_per_second = 20;
    m.update(1.0, 0.016);
    CHECK_NEAR(m.level_db(), 0.0, 1e-3, "instant attack");
    m.update(0.0, 0.5);
    CHECK_NEAR(m.level_db(), -10.0, 1e-3, "linear release");
    MeterBallistics h;
    h.peak_hold_seconds = 1.0; h.peak_fall_db_per_second = 12;
    h.update(0.5, 0.016);
    const double peak = h.peak_db();
    h.update(0.0, 0.5);
    CHECK_NEAR(h.peak_db(), peak, 1e-9, "peak holds");
    h.update(0.0, 1.0); h.update(0.0, 1.0);
    CHECK(h.peak_db() < peak, "peak falls after the hold");
    h.update(1.0, 0.016);
    CHECK(h.clipped(), "clip latches");
    h.reset_clip();
    CHECK(!h.clipped(), "clip resets");

    LevelBridge b(2);
    b.submit(0, 0.2f); b.submit(0, 0.8f); b.submit(0, 0.5f); b.submit(0, std::nanf(""));
    CHECK(b.collect(0) == 0.8f && b.collect(0) == 0.f && b.collect(1) == 0.f, "bridge keeps the max until collected");
    LevelBridge shared(1);
    std::thread t1([&] { for (int i = 1; i <= 1000; ++i) shared.submit(0, static_cast<float>(i)); });
    std::thread t2([&] { for (int i = 1; i <= 1000; ++i) shared.submit(0, static_cast<float>(2000 - i)); });
    t1.join(); t2.join();
    CHECK(shared.collect(0) == 1999.f, "concurrent submitters never lose the maximum");
    SpscRing<int> q(4);
    for (int i = 0; i < 4; ++i) CHECK(q.try_write(i), "ring accepts up to capacity");
    CHECK(!q.try_write(99), "full ring drops");
    int v = -1;
    for (int i = 0; i < 4; ++i) CHECK(q.try_read(v) && v == i, "ring is FIFO");
    CHECK(!q.try_read(v), "empty ring reads nothing");
}

static void parameters() {
    ParameterRange freq(20, 20000, 1000, std::make_shared<LogMapping>());
    CHECK_NEAR(freq.from_normalized(freq.to_normalized(1000)), 1000, 1e-6, "log mapping round-trips");
    CHECK_NEAR(freq.to_normalized(std::sqrt(20.0 * 20000.0)), 0.5, 1e-9, "geometric mean is mid-travel");
    ParameterRange fader(-100, 6, 0, PiecewiseMapping::fader_db());
    CHECK_NEAR(fader.to_normalized(0), 0.75, 1e-9, "unity gain sits at 75% travel");
    CHECK_NEAR(fader.from_normalized(0.75), 0.0, 1e-9, "75% travel is unity gain");
    CHECK(fader.from_normalized(0) == -100, "bottom of the fader is -inf");
    ParameterRange stepped(0, 10, 5, nullptr, 2);
    CHECK(stepped.constrain(4.4) == 4 && stepped.constrain(99) == 10 && stepped.constrain(std::nan("")) == stepped.default_value(), "steps quantise and clamp");
    bool threw = false;
    try { ParameterRange bad(0, 10, 1, std::make_shared<LogMapping>()); } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw, "log ranges reject min <= 0");
}

static void video_layout() {
    auto r = VideoLayout::compute_destination({1920, 1080}, 1, {1000, 1000}, VideoFitMode::Fit);
    CHECK_NEAR(r.width, 1000, 0.01, "fit width"); CHECK_NEAR(r.height, 562.5, 0.01, "fit height"); CHECK_NEAR(r.y, 218.75, 0.01, "letterboxed vertically");
    auto fill = VideoLayout::compute_destination({1920, 1080}, 1, {1000, 1000}, VideoFitMode::Fill);
    CHECK(fill.width >= 1000 && fill.height >= 999.99f, "fill covers the view");
    auto par = VideoLayout::compute_destination({720, 480}, 1.2121f, {2000, 2000}, VideoFitMode::ActualSize);
    CHECK_NEAR(par.width, 720 * 1.2121f, 0.01, "pixel aspect widens the display");
    auto pt = VideoLayout::view_to_frame({300, 150}, {100, 50, 400, 200}, {1920, 1080});
    CHECK_NEAR(pt.x, 960, 0.01, "view to frame x"); CHECK_NEAR(pt.y, 540, 0.01, "view to frame y");
}

static void widgets_through_the_pipeline() {
    // ---- level meter: tick moves the level, rendering emits lit segments, click resets
    auto bridge = std::make_shared<LevelBridge>(2);
    Harness<LevelMeter> hm(40, 200, 2, bridge);
    bridge->submit(0, 0.5f); bridge->submit(1, 1.0f);
    hm.window.tick_all(0.016);
    CHECK(hm.widget->channel(0).level_db() < -5 && hm.widget->channel(1).clipped(), "meter follows the bridge and latches clipping");
    auto list = hm.window.build_display_list();
    CHECK(list.count(DrawKind::FillRect) >= 10, "meter draws backgrounds, zones, peak marks and LEDs");
    hm.window.process_pointer_pressed(ptr(30, 100)); hm.window.process_pointer_released(ptr(30, 100));
    CHECK(!hm.widget->channel(1).clipped(), "clicking the meter resets the clip LED");

    // ---- knob: drag up raises the value, edit events group the drag, double click resets
    Harness<Knob> hk(56, 76, ParameterRange(0, 100, 50));
    int starts = 0, ends = 0, changes = 0; double last = 0;
    hk.widget->edit_started.connect([&] { ++starts; });
    hk.widget->edit_ended.connect([&] { ++ends; });
    hk.widget->value_changed.connect([&](double v) { ++changes; last = v; });
    hk.window.process_pointer_pressed(ptr(28, 30, PointerButton::Left, 0));
    hk.window.process_pointer_moved(ptr(28, 10));            // 20 px up of 200 px = +10%
    hk.window.process_pointer_released(ptr(28, 10, PointerButton::Left, 10));
    CHECK_NEAR(hk.widget->value(), 60, 1e-6, "dragging up 20 px raises a 0..100 knob by 10");
    CHECK(starts == 1 && ends == 1 && changes == 1 && last == hk.widget->value(), "a drag is one begin/end edit group");
    hk.widget->set_value(10);
    CHECK(changes == 1, "programmatic set_value never raises value_changed");
    hk.window.process_pointer_pressed(ptr(28, 30, PointerButton::Left, 5000));
    hk.window.process_pointer_released(ptr(28, 30, PointerButton::Left, 5010));
    hk.window.process_pointer_pressed(ptr(28, 30, PointerButton::Left, 5100));
    hk.window.process_pointer_released(ptr(28, 30, PointerButton::Left, 5110));
    CHECK_NEAR(hk.widget->value(), 50, 1e-6, "double click resets to the default");
    PointerEventArgs wheel = ptr(28, 30, PointerButton::None); wheel.wheel_delta = 120;
    hk.window.process_pointer_wheel(wheel);
    CHECK(hk.widget->value() > 50, "wheel up raises the value");
    auto klist = hk.window.build_display_list();
    CHECK(klist.count(DrawKind::StrokePath) >= 2 && klist.count(DrawKind::Text) >= 1, "knob draws its arcs and value text");

    // ---- fader: clicking the track jumps there
    auto fader = Fader::create_gain_fader();
    auto* fp = fader.get();
    fp->set_width(64); fp->set_height(200);
    Window fw("f", 100, 220);
    fw.set_content(std::move(fader));
    fw.update_layout();
    fw.process_pointer_pressed(ptr(32, 20, PointerButton::Left, 0));   // near the top of the track
    fw.process_pointer_released(ptr(32, 20, PointerButton::Left, 5));
    CHECK(fp->value() > 0, "clicking near the top of the track raises the gain above unity");

    // ---- transport: clicking play raises the request; the host owns the state
    Harness<TransportBar> ht(420, 40);
    int play = 0;
    ht.widget->play_pause_requested.connect([&] { ++play; });
    const Rect pr = ht.widget->part_rect(TransportBar::Part::Play);
    const float x = pr.center_x() + ht.widget->bounds().x, y = pr.center_y() + ht.widget->bounds().y;
    ht.window.process_pointer_pressed(ptr(x, y)); ht.window.process_pointer_released(ptr(x, y));
    CHECK_EQ(play, 1, "clicking play requests play/pause");
    ht.widget->frame_rate = FrameRate::f25();
    ht.widget->set_position(61.0);
    auto tl = ht.window.build_display_list();
    bool has_tc = false;
    for (const auto& c : tl.commands()) if (c.kind == DrawKind::Text && c.text == "00:01:01:00") has_tc = true;
    CHECK(has_tc, "the transport shows the timecode");

    // ---- waveform + ruler share one viewport
    auto vp = std::make_shared<TimeViewport>();
    std::vector<float> sine(48000);
    for (std::size_t i = 0; i < sine.size(); ++i) sine[i] = 0.8f * std::sin(static_cast<float>(i) * 0.05f);
    Window ww("w", 400, 300);
    auto panel = std::make_unique<StackPanel>();
    auto* wf = panel->add_child(std::make_unique<WaveformView>(vp));
    auto* ruler = panel->add_child(std::make_unique<TimeRuler>(vp));
    wf->set_width(400); wf->set_height(120); ruler->set_width(400); ruler->set_height(28);
    wf->source = std::make_shared<MemoryWaveformSource>(std::vector<std::vector<float>>{sine}, 48000);
    ww.set_content(std::move(panel));
    ww.update_layout();
    vp->fit_range(0, 1.0, 0);
    double sought = -1;
    wf->seek_requested.connect([&](double t) { sought = t; });
    auto wl = ww.build_display_list();
    CHECK(wl.count(DrawKind::FillRect) > 300, "the waveform draws a column per pixel");
    ww.process_pointer_pressed(ptr(200, 50)); ww.process_pointer_released(ptr(200, 50));
    CHECK(sought > 0.45 && sought < 0.55, "clicking the waveform seeks to that time");
    double scrubbed = -1;
    ruler->seek_requested.connect([&](double t) { scrubbed = t; });
    ww.process_pointer_pressed(ptr(100, 130 + 10)); ww.process_pointer_released(ptr(100, 140));
    CHECK(scrubbed > 0.2 && scrubbed < 0.3, "clicking the ruler scrubs");
    const double before = vp->pixels_per_second();
    PointerEventArgs zoom = ptr(200, 50, PointerButton::None); zoom.wheel_delta = 120; zoom.ctrl = true;
    ww.process_pointer_wheel(zoom);
    CHECK(vp->pixels_per_second() > before, "Ctrl+wheel zooms the shared viewport (both widgets follow)");

    // ---- video surface: Ctrl+wheel zoom keeps the point under the cursor fixed; frame draws as an RGBA surface
    Harness<VideoSurface> hv(640, 360);
    hv.widget->set_frame(VideoFrame{7, 1920, 1080, 1.f, 0});
    auto vl = hv.window.build_display_list();
    std::uint32_t drawn_surface = 0;
    for (const auto& c : vl.commands()) if (c.kind == DrawKind::RgbaSurface) drawn_surface = c.surface_id;
    CHECK(vl.count(DrawKind::RgbaSurface) == 1 && drawn_surface == 7, "the frame draws from its RGBA surface");
    PointerEventArgs vz = ptr(100, 100, PointerButton::None); vz.wheel_delta = 120; vz.ctrl = true;
    const Point before_pt = VideoLayout::view_to_frame({100, 100}, hv.widget->frame_rect(), {1920, 1080});
    hv.window.process_pointer_wheel(vz);
    const Point after_pt = VideoLayout::view_to_frame({100, 100}, hv.widget->frame_rect(), {1920, 1080});
    CHECK_NEAR(after_pt.x, before_pt.x, 0.5, "zoom keeps the frame point under the cursor (x)");
    CHECK_NEAR(after_pt.y, before_pt.y, 0.5, "zoom keeps the frame point under the cursor (y)");
}

static void spsc_ring_concurrent() {
    bool bad0 = false, bad1 = false, bad3 = false;
    try { SpscRing<int> r(0); } catch (const std::invalid_argument&) { bad0 = true; }
    try { SpscRing<int> r(1); } catch (const std::invalid_argument&) { bad1 = true; }
    try { SpscRing<int> r(3); } catch (const std::invalid_argument&) { bad3 = true; }
    CHECK(bad0 && bad1 && bad3, "SpscRing rejects non-power-of-two capacities");

    constexpr int kCount = 50000;
    SpscRing<int> ring(256);
    bool order_ok = true;
    int received = 0;
    std::thread producer([&] {
        for (int i = 0; i < kCount; ++i) {
            while (!ring.try_write(i)) std::this_thread::yield();
        }
    });
    std::thread consumer([&] {
        int val = -1;
        while (received < kCount) {
            if (ring.try_read(val)) {
                if (val != received) order_ok = false;
                ++received;
            } else {
                std::this_thread::yield();
            }
        }
    });
    producer.join();
    consumer.join();
    CHECK(order_ok && received == kCount, "SpscRing delivers 50,000 items across threads in strict FIFO order");
}

int main() {
    timecode();
    viewport_and_clock();
    peak_pyramid();
    meter_and_bridge();
    spsc_ring_concurrent();
    parameters();
    video_layout();
    widgets_through_the_pipeline();
    return finish("iui-media");
}
