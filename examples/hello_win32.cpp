// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// A runnable Windows app on the Win32 connector: transport bar, ruler + waveform on a shared time axis, level meters fed from a
// simulated audio thread, a knob and a gain fader. Build with the CMake target `hello_win32` on Windows.
#include <atomic>
#include <chrono>
#include <cmath>
#include <thread>
#include "iui/core/window/window.hpp"
#include "iui/media/audio/audio.hpp"
#include "iui/media/transport/transport.hpp"
#include "iui/platform/win32/host/win32_platform.hpp"

using namespace iui;
using namespace iui::media;

int main() {
    iui::win32::Win32Platform::use();                             // pick the connector once, before the first window

    Window window("iui media demo", 960, 520);
    auto root = std::make_unique<StackPanel>(StackPanel::Orientation::Vertical, 6.f);

    auto transport = std::make_unique<TransportBar>();
    transport->set_height(40);
    transport->frame_rate = FrameRate::f25();
    auto* transport_ptr = root->add_child(std::move(transport));

    auto viewport = std::make_shared<TimeViewport>();
    auto ruler = std::make_unique<TimeRuler>(viewport);
    ruler->set_height(28);
    auto* ruler_ptr = root->add_child(std::move(ruler));

    std::vector<float> tone(48000 * 8);
    for (std::size_t i = 0; i < tone.size(); ++i)
        tone[i] = 0.7f * std::sin(static_cast<float>(i) * 0.03f) * (0.5f + 0.5f * std::sin(static_cast<float>(i) * 0.00005f));
    auto wave = std::make_unique<WaveformView>(viewport);
    wave->set_height(160);
    wave->source = std::make_shared<MemoryWaveformSource>(std::vector<std::vector<float>>{tone}, 48000);
    auto* wave_ptr = root->add_child(std::move(wave));
    viewport->fit_range(0, 8.0, 0.0);

    auto row = std::make_unique<StackPanel>(StackPanel::Orientation::Horizontal, 12.f);
    row->set_height(190);
    auto bridge = std::make_shared<LevelBridge>(2);
    auto meter = std::make_unique<LevelMeter>(2, bridge);
    meter->set_width(48);
    row->add_child(std::move(meter));
    auto knob = std::make_unique<Knob>(ParameterRange(20, 20000, 1000, std::make_shared<LogMapping>()));
    knob->label = "Cutoff"; knob->set_width(72);
    knob->value_formatter = [](double hz) { char b[24]; std::snprintf(b, sizeof b, hz >= 1000 ? "%.1f kHz" : "%.0f Hz", hz >= 1000 ? hz / 1000 : hz); return std::string(b); };
    row->add_child(std::move(knob));
    auto fader = Fader::create_gain_fader();
    fader->label = "Gain"; fader->set_width(72);
    row->add_child(std::move(fader));
    root->add_child(std::move(row));
    window.set_content(std::move(root));

    // Transport and the waveform drive a (simulated) playback position.
    std::atomic<bool> running{true};
    auto position = std::make_shared<std::atomic<double>>(0.0);
    transport_ptr->play_pause_requested.connect([=] { transport_ptr->set_playing(!transport_ptr->is_playing()); });
    transport_ptr->go_to_start_requested.connect([=] { position->store(0.0); });
    wave_ptr->seek_requested.connect([=](double t) { position->store(t); });
    ruler_ptr->seek_requested.connect([=](double t) { position->store(t); });

    // A stand-in audio thread: submits peaks wait-free, and posts playhead updates to the UI thread.
    std::thread audio([&] {
        double t = 0;
        while (running) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            if (transport_ptr->is_playing()) t = position->load() + 0.01, position->store(t);
            const float level = static_cast<float>(0.5 + 0.45 * std::sin(t * 6.0));
            bridge->submit(0, level); bridge->submit(1, level * 0.8f);
            if (auto* d = window.dispatcher())
                d->post([=] { transport_ptr->set_position(position->load()); ruler_ptr->set_playhead_time(position->load()); wave_ptr->playhead_time = position->load(); });
        }
    });

    const int code = Application::run(window);
    running = false;
    audio.join();
    return code;
}
