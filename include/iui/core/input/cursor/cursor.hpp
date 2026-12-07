// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "iui/core/base/geometry.hpp"
#include "iui/core/input/types/input_types.hpp"

namespace iui {

class ICursorHandleProvider;

/// Logical mouse cursor (standard system cursor, hidden cursor, file-backed .cur/.ani, or ARGB pixel cursor).
class Cursor {
public:
    ~Cursor();
    Cursor(const Cursor&) = delete;
    Cursor& operator=(const Cursor&) = delete;

    const std::string& name() const { return name_; }
    int width() const { return width_; }
    int height() const { return height_; }
    int hotspot_x() const { return hotspot_x_; }
    int hotspot_y() const { return hotspot_y_; }
    std::optional<StandardCursor> standard() const { return standard_; }
    bool is_hidden() const { return hidden_; }
    const std::string& file_path() const { return file_; }
    const std::vector<std::uint32_t>& pixels() const { return pixels_; }
    bool owns_handle() const { return owns_handle_; }

    /// Native cursor handle, lazily acquired from PlatformServices::cursors(). Zero when headless or hidden.
    std::intptr_t handle();
    void dispose();

    static std::shared_ptr<Cursor> arrow();
    static std::shared_ptr<Cursor> i_beam();
    static std::shared_ptr<Cursor> wait();
    static std::shared_ptr<Cursor> cross();
    static std::shared_ptr<Cursor> up_arrow();
    static std::shared_ptr<Cursor> size_nwse();
    static std::shared_ptr<Cursor> size_nesw();
    static std::shared_ptr<Cursor> size_we();
    static std::shared_ptr<Cursor> size_ns();
    static std::shared_ptr<Cursor> size_all();
    static std::shared_ptr<Cursor> no();
    static std::shared_ptr<Cursor> hand();
    static std::shared_ptr<Cursor> app_starting();
    static std::shared_ptr<Cursor> help();
    static std::shared_ptr<Cursor> none();

    static std::shared_ptr<Cursor> from_standard(StandardCursor s);
    static std::shared_ptr<Cursor> from_file(const std::string& path);
    static std::shared_ptr<Cursor> from_pixels(std::string name, int width, int height,
                                               const std::vector<std::uint32_t>& argb, int hot_x, int hot_y);

private:
    Cursor(std::string name, StandardCursor s) : name_(std::move(name)), standard_(s) {}
    Cursor(std::string name, bool hidden) : name_(std::move(name)), hidden_(hidden) {}
    Cursor(std::string name, std::string file) : name_(std::move(name)), file_(std::move(file)), owns_handle_(true) {}
    Cursor(std::string name, int w, int h, std::vector<std::uint32_t> px, int hx, int hy)
        : name_(std::move(name)), width_(w), height_(h), hotspot_x_(hx), hotspot_y_(hy),
          pixels_(std::move(px)), owns_handle_(true) {}

    std::string name_;
    int width_ = 0, height_ = 0, hotspot_x_ = 0, hotspot_y_ = 0;
    std::optional<StandardCursor> standard_;
    bool hidden_ = false;
    std::string file_;
    std::vector<std::uint32_t> pixels_;
    bool owns_handle_ = false;
    bool disposed_ = false;
    std::intptr_t handle_ = 0;
    ICursorHandleProvider* provider_ = nullptr;
};

} // namespace iui
