// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/input/cursor/cursor.hpp"
#include <filesystem>
#include <stdexcept>
#include "iui/core/platform/platform.hpp"

namespace iui {

Cursor::~Cursor() { dispose(); }

std::intptr_t Cursor::handle() {
    if (disposed_) throw std::logic_error("Cursor has been disposed.");
    if (handle_ != 0 || hidden_) return handle_;
    provider_ = PlatformServices::cursors();
    if (provider_ && standard_.has_value()) {
        handle_ = provider_->create_handle(*standard_);
    }
    return handle_;
}

void Cursor::dispose() {
    if (disposed_) return;
    disposed_ = true;
    if (owns_handle_ && handle_ != 0 && provider_) provider_->destroy_handle(handle_);
    handle_ = 0;
}

std::shared_ptr<Cursor> Cursor::arrow() { static auto c = std::shared_ptr<Cursor>(new Cursor("Arrow", StandardCursor::Arrow)); return c; }
std::shared_ptr<Cursor> Cursor::i_beam() { static auto c = std::shared_ptr<Cursor>(new Cursor("IBeam", StandardCursor::IBeam)); return c; }
std::shared_ptr<Cursor> Cursor::wait() { static auto c = std::shared_ptr<Cursor>(new Cursor("Wait", StandardCursor::Wait)); return c; }
std::shared_ptr<Cursor> Cursor::cross() { static auto c = std::shared_ptr<Cursor>(new Cursor("Cross", StandardCursor::Cross)); return c; }
std::shared_ptr<Cursor> Cursor::up_arrow() { static auto c = std::shared_ptr<Cursor>(new Cursor("UpArrow", StandardCursor::UpArrow)); return c; }
std::shared_ptr<Cursor> Cursor::size_nwse() { static auto c = std::shared_ptr<Cursor>(new Cursor("SizeNWSE", StandardCursor::SizeNWSE)); return c; }
std::shared_ptr<Cursor> Cursor::size_nesw() { static auto c = std::shared_ptr<Cursor>(new Cursor("SizeNESW", StandardCursor::SizeNESW)); return c; }
std::shared_ptr<Cursor> Cursor::size_we() { static auto c = std::shared_ptr<Cursor>(new Cursor("SizeWE", StandardCursor::SizeWE)); return c; }
std::shared_ptr<Cursor> Cursor::size_ns() { static auto c = std::shared_ptr<Cursor>(new Cursor("SizeNS", StandardCursor::SizeNS)); return c; }
std::shared_ptr<Cursor> Cursor::size_all() { static auto c = std::shared_ptr<Cursor>(new Cursor("SizeAll", StandardCursor::SizeAll)); return c; }
std::shared_ptr<Cursor> Cursor::no() { static auto c = std::shared_ptr<Cursor>(new Cursor("No", StandardCursor::No)); return c; }
std::shared_ptr<Cursor> Cursor::hand() { static auto c = std::shared_ptr<Cursor>(new Cursor("Hand", StandardCursor::Hand)); return c; }
std::shared_ptr<Cursor> Cursor::app_starting() { static auto c = std::shared_ptr<Cursor>(new Cursor("AppStarting", StandardCursor::AppStarting)); return c; }
std::shared_ptr<Cursor> Cursor::help() { static auto c = std::shared_ptr<Cursor>(new Cursor("Help", StandardCursor::Help)); return c; }
std::shared_ptr<Cursor> Cursor::none() { static auto c = std::shared_ptr<Cursor>(new Cursor("None", true)); return c; }

std::shared_ptr<Cursor> Cursor::from_standard(StandardCursor s) {
    switch (s) {
        case StandardCursor::IBeam: return i_beam();
        case StandardCursor::Wait: return wait();
        case StandardCursor::Cross: return cross();
        case StandardCursor::UpArrow: return up_arrow();
        case StandardCursor::SizeNWSE: return size_nwse();
        case StandardCursor::SizeNESW: return size_nesw();
        case StandardCursor::SizeWE: return size_we();
        case StandardCursor::SizeNS: return size_ns();
        case StandardCursor::SizeAll: return size_all();
        case StandardCursor::No: return no();
        case StandardCursor::Hand: return hand();
        case StandardCursor::AppStarting: return app_starting();
        case StandardCursor::Help: return help();
        default: return arrow();
    }
}

std::shared_ptr<Cursor> Cursor::from_file(const std::string& path) {
    if (path.empty()) throw std::invalid_argument("Cursor file path is empty.");
    std::string fname = std::filesystem::path(path).filename().string();
    return std::shared_ptr<Cursor>(new Cursor(fname.empty() ? path : fname, path));
}

std::shared_ptr<Cursor> Cursor::from_pixels(std::string name, int width, int height,
                                            const std::vector<std::uint32_t>& argb, int hot_x, int hot_y) {
    if (width <= 0 || height <= 0) throw std::out_of_range("Cursor size must be positive.");
    if (static_cast<int>(argb.size()) != width * height) throw std::invalid_argument("Pixel count must equal width * height.");
    if (hot_x < 0 || hot_x >= width || hot_y < 0 || hot_y >= height) throw std::out_of_range("Hotspot must lie inside cursor.");
    return std::shared_ptr<Cursor>(new Cursor(std::move(name), width, height, argb, hot_x, hot_y));
}

} // namespace iui
