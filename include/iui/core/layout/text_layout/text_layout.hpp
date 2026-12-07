// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <string>
#include <string_view>
#include <vector>
#include "iui/core/base/geometry.hpp"
#include "iui/core/text/text.hpp"

namespace iui {

struct TextLayoutOptions {
    std::string font_family = "Segoe UI";
    float font_size = 12.f;
    FontWeight font_weight = FontWeight::Normal;
    FontStyle font_style = FontStyle::Normal;
    TextAlignment alignment = TextAlignment::Left;
    float line_height = kNaN;
    bool wrap = false;

    TextStyle to_style() const {
        return {font_family.empty() ? "Segoe UI" : font_family,
                font_size, static_cast<float>(font_weight), font_style != FontStyle::Normal};
    }
};

struct TextRange {
    int start = 0;
    int length = 0;
    int end() const { return start + length; }
    bool contains(int i) const { return i >= start && i <= end(); }
    bool operator==(const TextRange&) const = default;
};

struct TextLine {
    int start = 0;
    int length = 0;
    float y = 0.f;
    float height = 0.f;
    float width = 0.f;
};

struct CaretGeometry {
    float x = 0.f;
    float y = 0.f;
    float width = 1.f;
    float height = 14.f;
};

/// Result of laying out UTF-8 text: line breaks, caret stops, hit testing, and selection rectangles.
/// All indices are UTF-8 byte offsets aligned on codepoint/grapheme boundaries.
class TextLayoutResult {
public:
    TextLayoutResult() = default;
    TextLayoutResult(std::string text, TextLayoutOptions options, Size size,
                     std::vector<TextLine> lines, std::vector<int> boundaries,
                     std::vector<std::vector<float>> line_stops = {}, float align_width = 0.f);

    const std::string& text() const { return text_; }
    const TextLayoutOptions& options() const { return options_; }
    const Size& size() const { return size_; }
    const std::vector<TextLine>& lines() const { return lines_; }
    const std::vector<int>& grapheme_boundaries() const { return boundaries_; }
    std::vector<TextRange> composition_ranges;

    float alignment_width() const { return align_width_ > 0.f ? align_width_ : size_.width; }
    float line_prefix_width(int line_index, int local_byte_offset) const;

    int clamp_caret(int byte_index) const;
    int previous_grapheme(int byte_index) const;
    int next_grapheme(int byte_index) const;
    int previous_word(int byte_index) const;
    int next_word(int byte_index) const;
    int line_for_caret(int byte_index) const;
    CaretGeometry get_caret(int byte_index) const;
    int hit_test(float x, float y) const;
    std::vector<Rect> get_selection_rects(TextRange range) const;

private:
    float alignment_offset(const TextLine& line) const;
    bool is_boundary(int byte_index) const;
    float caret_width() const { return std::max(1.f, options_.font_size * 0.06f); }

    std::string text_;
    TextLayoutOptions options_;
    Size size_{};
    std::vector<TextLine> lines_;
    std::vector<int> boundaries_;
    std::vector<std::vector<float>> line_stops_;
    float align_width_ = 0.f;
};

class TextLayoutEngine {
public:
    static TextLayoutResult layout(std::string_view text, const TextLayoutOptions& options, Size available);
    static Size measure(std::string_view text, const TextLayoutOptions& options, Size available);
    static TextLayoutResult layout_cached(std::string_view text, const TextLayoutOptions& options, Size available);
    static void clear_cache();
    static float measure_width(std::string_view text, const TextLayoutOptions& options);
    static float estimate_width(std::string_view text, const TextLayoutOptions& options) { return measure_width(text, options); }
    /// UTF-8 grapheme/codepoint boundaries (byte offsets from 0 to text.size() inclusive).
    static std::vector<int> grapheme_boundaries(std::string_view utf8);
};

} // namespace iui
