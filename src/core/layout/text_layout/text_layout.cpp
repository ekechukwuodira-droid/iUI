// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/layout/text_layout/text_layout.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <mutex>
#include <unordered_map>

namespace iui {

namespace {

bool is_ascii_space(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

bool is_combining_mark(char32_t cp) {
    return (cp >= 0x0300 && cp <= 0x036F) || (cp >= 0x1AB0 && cp <= 0x1AFF) ||
           (cp >= 0x1DC0 && cp <= 0x1DFF) || (cp >= 0x20D0 && cp <= 0x20FF) ||
           (cp >= 0xFE20 && cp <= 0xFE2F) || cp == 0x200D;
}

int decode_utf8(std::string_view s, std::size_t i, char32_t& cp) {
    unsigned char b = static_cast<unsigned char>(s[i]);
    cp = b;
    int len = 1;
    if (b >= 0xF0) { cp = b & 0x07; len = 4; }
    else if (b >= 0xE0) { cp = b & 0x0F; len = 3; }
    else if (b >= 0xC0) { cp = b & 0x1F; len = 2; }
    int actual = 1;
    for (int k = 1; k < len && i + static_cast<std::size_t>(k) < s.size(); ++k) {
        unsigned char c = static_cast<unsigned char>(s[i + static_cast<std::size_t>(k)]);
        if ((c & 0xC0) != 0x80) break;
        cp = (cp << 6) | (c & 0x3F);
        ++actual;
    }
    return actual;
}

int next_boundary(const std::vector<int>& boundaries, int index) {
    for (int b : boundaries) if (b > index) return b;
    return index + 1;
}

std::mutex g_layout_cache_mutex;
std::unordered_map<std::string, TextLayoutResult> g_layout_cache;

} // namespace

TextLayoutResult::TextLayoutResult(std::string text, TextLayoutOptions options, Size size,
                                   std::vector<TextLine> lines, std::vector<int> boundaries,
                                   std::vector<std::vector<float>> line_stops, float align_width)
    : text_(std::move(text)), options_(std::move(options)), size_(size),
      lines_(std::move(lines)), boundaries_(std::move(boundaries)),
      line_stops_(std::move(line_stops)), align_width_(align_width) {}

float TextLayoutResult::line_prefix_width(int line_index, int local_byte_offset) const {
    if (line_index < 0 || line_index >= static_cast<int>(lines_.size())) return 0.f;
    const auto& line = lines_[static_cast<std::size_t>(line_index)];
    int local = std::clamp(local_byte_offset, 0, line.length);
    if (static_cast<std::size_t>(line_index) < line_stops_.size() &&
        static_cast<int>(line_stops_[static_cast<std::size_t>(line_index)].size()) == line.length + 1) {
        return line_stops_[static_cast<std::size_t>(line_index)][static_cast<std::size_t>(local)];
    }
    return TextMeasurement::width(std::string_view(text_).substr(static_cast<std::size_t>(line.start), static_cast<std::size_t>(local)), options_.to_style());
}

float TextLayoutResult::alignment_offset(const TextLine& line) const {
    if (options_.alignment == TextAlignment::Center) return std::max(0.f, (alignment_width() - line.width) * 0.5f);
    if (options_.alignment == TextAlignment::Right) return std::max(0.f, alignment_width() - line.width);
    return 0.f;
}

bool TextLayoutResult::is_boundary(int index) const {
    return std::binary_search(boundaries_.begin(), boundaries_.end(), index);
}

int TextLayoutResult::clamp_caret(int index) const {
    return std::clamp(index, 0, static_cast<int>(text_.size()));
}

int TextLayoutResult::previous_grapheme(int index) const {
    index = clamp_caret(index);
    for (int i = static_cast<int>(boundaries_.size()) - 1; i >= 0; --i) {
        if (boundaries_[static_cast<std::size_t>(i)] < index) return boundaries_[static_cast<std::size_t>(i)];
    }
    return 0;
}

int TextLayoutResult::next_grapheme(int index) const {
    index = clamp_caret(index);
    for (int b : boundaries_) {
        if (b > index) return b;
    }
    return static_cast<int>(text_.size());
}

int TextLayoutResult::previous_word(int index) const {
    index = clamp_caret(index);
    while (index > 0 && is_ascii_space(text_[static_cast<std::size_t>(index - 1)])) index = previous_grapheme(index);
    while (index > 0 && !is_ascii_space(text_[static_cast<std::size_t>(index - 1)])) index = previous_grapheme(index);
    return index;
}

int TextLayoutResult::next_word(int index) const {
    index = clamp_caret(index);
    int n = static_cast<int>(text_.size());
    while (index < n && !is_ascii_space(text_[static_cast<std::size_t>(index)])) index = next_grapheme(index);
    while (index < n && is_ascii_space(text_[static_cast<std::size_t>(index)])) index = next_grapheme(index);
    return index;
}

int TextLayoutResult::line_for_caret(int index) const {
    index = clamp_caret(index);
    for (int i = 0; i < static_cast<int>(lines_.size()); ++i) {
        const auto& l = lines_[static_cast<std::size_t>(i)];
        if (index >= l.start && index <= l.start + l.length) return i;
    }
    return std::max(0, static_cast<int>(lines_.size()) - 1);
}

CaretGeometry TextLayoutResult::get_caret(int index) const {
    index = clamp_caret(index);
    for (int i = 0; i < static_cast<int>(lines_.size()); ++i) {
        const auto& line = lines_[static_cast<std::size_t>(i)];
        if (index < line.start || index > line.start + line.length) continue;
        if (index == line.start + line.length && i + 1 < static_cast<int>(lines_.size()) &&
            lines_[static_cast<std::size_t>(i + 1)].start == index) continue;
        return {alignment_offset(line) + line_prefix_width(i, index - line.start), line.y, caret_width(), line.height};
    }
    float lh = (is_nan(options_.line_height) || options_.line_height <= 0.f)
        ? TextMeasurement::line_metrics(options_.to_style()).line_height : options_.line_height;
    return {0.f, 0.f, caret_width(), std::max(1.f, lh)};
}

int TextLayoutResult::hit_test(float x, float y) const {
    if (lines_.empty()) return 0;
    int line_index = 0;
    float best_line = std::numeric_limits<float>::infinity();
    for (int i = 0; i < static_cast<int>(lines_.size()); ++i) {
        const auto& l = lines_[static_cast<std::size_t>(i)];
        float d = y < l.y ? l.y - y : (y > l.y + l.height ? y - (l.y + l.height) : 0.f);
        if (d < best_line) { best_line = d; line_index = i; }
    }
    const auto& line = lines_[static_cast<std::size_t>(line_index)];
    float local = x - alignment_offset(line);
    int best = 0;
    float best_dist = std::numeric_limits<float>::infinity();
    for (int k = 0; k <= line.length; ++k) {
        if (k > 0 && k < line.length && !is_boundary(line.start + k)) continue;
        float d = std::fabs(line_prefix_width(line_index, k) - local);
        if (d < best_dist) { best_dist = d; best = k; }
    }
    return line.start + best;
}

std::vector<Rect> TextLayoutResult::get_selection_rects(TextRange range) const {
    std::vector<Rect> list;
    if (range.length <= 0) return list;
    for (int i = 0; i < static_cast<int>(lines_.size()); ++i) {
        const auto& line = lines_[static_cast<std::size_t>(i)];
        int a = std::max(range.start, line.start);
        int b = std::min(range.end(), line.start + line.length);
        if (b <= a) continue;
        float before = line_prefix_width(i, a - line.start);
        float after = line_prefix_width(i, b - line.start);
        list.push_back({alignment_offset(line) + before, line.y, std::max(1.f, after - before), line.height});
    }
    return list;
}

std::vector<int> TextLayoutEngine::grapheme_boundaries(std::string_view utf8) {
    std::vector<int> result;
    result.push_back(0);
    std::size_t i = 0;
    bool prev_zwj = false;
    while (i < utf8.size()) {
        char32_t cp = 0;
        int len = decode_utf8(utf8, i, cp);
        if (i > 0 && !is_combining_mark(cp) && !prev_zwj) {
            if (!(cp == '\n' && utf8[i - 1] == '\r')) {
                result.push_back(static_cast<int>(i));
            }
        }
        prev_zwj = (cp == 0x200D);
        i += static_cast<std::size_t>(len);
    }
    if (result.back() != static_cast<int>(utf8.size())) {
        result.push_back(static_cast<int>(utf8.size()));
    }
    return result;
}

TextLayoutResult TextLayoutEngine::layout(std::string_view text, const TextLayoutOptions& options, Size available) {
    constexpr float kWrapTolerance = 0.5f;
    TextStyle st = options.to_style();
    float line_height = (is_nan(options.line_height) || options.line_height <= 0.f)
        ? TextMeasurement::line_metrics(st).line_height : options.line_height;
    float max_width = (is_nan(available.width) || !is_finite(available.width) || available.width <= 0.f)
        ? std::numeric_limits<float>::infinity() : available.width;

    std::vector<TextLine> lines;
    std::vector<std::vector<float>> line_stops;
    auto boundaries = grapheme_boundaries(text);
    float widest = 0.f, y = 0.f;
    int text_len = static_cast<int>(text.size());
    int para_start = 0;

    while (para_start <= text_len) {
        std::size_t nl_pos = text.find('\n', static_cast<std::size_t>(para_start));
        int para_end = (nl_pos == std::string_view::npos) ? text_len : static_cast<int>(nl_pos);
        std::string_view para = text.substr(static_cast<std::size_t>(para_start), static_cast<std::size_t>(para_end - para_start));
        auto stops = TextMeasurement::caret_stops(para, st);
        auto width_between = [&](int a, int b) -> float {
            return stops[static_cast<std::size_t>(b - para_start)] - stops[static_cast<std::size_t>(a - para_start)];
        };

        if (para_start == para_end) {
            lines.push_back({para_start, 0, y, line_height, 0.f});
            line_stops.push_back({0.f});
            y += line_height;
        } else {
            int line_start = para_start;
            while (line_start < para_end) {
                int line_end = para_end;
                if (options.wrap && width_between(line_start, para_end) > max_width + kWrapTolerance) {
                    int fit = line_start;
                    for (int bx : boundaries) {
                        if (bx <= line_start) continue;
                        if (bx > para_end) break;
                        if (width_between(line_start, bx) > max_width + kWrapTolerance) break;
                        fit = bx;
                    }
                    if (fit == line_start) fit = next_boundary(boundaries, line_start);
                    line_end = std::min(para_end, fit);
                    if (line_end < para_end) {
                        if (text[static_cast<std::size_t>(line_end)] == ' ' || text[static_cast<std::size_t>(line_end)] == '\t') {
                            while (line_end < para_end &&
                                   (text[static_cast<std::size_t>(line_end)] == ' ' || text[static_cast<std::size_t>(line_end)] == '\t')) {
                                ++line_end;
                            }
                        } else {
                            int cand = -1;
                            for (int k = line_end - 1; k > line_start; --k) {
                                if (text[static_cast<std::size_t>(k)] == ' ' || text[static_cast<std::size_t>(k)] == '\t') {
                                    cand = k; break;
                                }
                            }
                            if (cand > line_start) line_end = cand + 1;
                        }
                    }
                }

                int visible_end = line_end;
                while (visible_end > line_start &&
                       (text[static_cast<std::size_t>(visible_end - 1)] == ' ' || text[static_cast<std::size_t>(visible_end - 1)] == '\t')) {
                    --visible_end;
                }
                float w = width_between(line_start, visible_end);
                lines.push_back({line_start, line_end - line_start, y, line_height, w});
                std::vector<float> local(static_cast<std::size_t>(line_end - line_start + 1), 0.f);
                float origin = stops[static_cast<std::size_t>(line_start - para_start)];
                for (int k = 0; k <= line_end - line_start; ++k) {
                    local[static_cast<std::size_t>(k)] = stops[static_cast<std::size_t>(line_start - para_start + k)] - origin;
                }
                line_stops.push_back(std::move(local));
                widest = std::max(widest, w);
                y += line_height;
                if (line_end <= line_start) line_end = next_boundary(boundaries, line_start);
                line_start = line_end;
            }
        }
        if (nl_pos == std::string_view::npos) break;
        para_start = para_end + 1;
    }

    float width_out = (is_nan(available.width) || !is_finite(available.width))
        ? widest : std::min(std::max(0.f, available.width), std::max(widest, 0.f));
    float align_width = (is_nan(available.width) || !is_finite(available.width) || available.width <= 0.f)
        ? widest : available.width;
    return TextLayoutResult(std::string(text), options, {width_out, std::max(line_height, y)},
                            std::move(lines), std::move(boundaries), std::move(line_stops), align_width);
}

Size TextLayoutEngine::measure(std::string_view text, const TextLayoutOptions& options, Size available) {
    return layout(text, options, available).size();
}

TextLayoutResult TextLayoutEngine::layout_cached(std::string_view text, const TextLayoutOptions& options, Size available) {
    std::string key;
    key.reserve(text.size() + 64);
    key.append(text);
    key.push_back('\x1f');
    key.append(options.font_family);
    key.push_back('\x1f');
    key.append(std::to_string(options.font_size));
    key.push_back('\x1f');
    key.append(std::to_string(static_cast<int>(options.font_weight)));
    key.push_back('\x1f');
    key.append(std::to_string(static_cast<int>(options.font_style)));
    key.push_back('\x1f');
    key.append(std::to_string(static_cast<int>(options.alignment)));
    key.push_back('\x1f');
    key.append(options.wrap ? "1" : "0");
    key.push_back('\x1f');
    key.append(std::to_string(available.width));

    {
        std::lock_guard<std::mutex> lock(g_layout_cache_mutex);
        auto it = g_layout_cache.find(key);
        if (it != g_layout_cache.end()) return it->second;
    }
    auto res = layout(text, options, available);
    {
        std::lock_guard<std::mutex> lock(g_layout_cache_mutex);
        if (g_layout_cache.size() > 512) g_layout_cache.clear();
        g_layout_cache.emplace(std::move(key), res);
    }
    return res;
}

void TextLayoutEngine::clear_cache() {
    std::lock_guard<std::mutex> lock(g_layout_cache_mutex);
    g_layout_cache.clear();
    TextMeasurement::clear_cache();
}

float TextLayoutEngine::measure_width(std::string_view text, const TextLayoutOptions& options) {
    return TextMeasurement::width(text, options.to_style());
}

} // namespace iui
