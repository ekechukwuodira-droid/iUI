// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace iui {

struct TextStyle {
    std::string family = "Segoe UI";
    float size = 12;
    float weight = 400;
    bool italic = false;
};

struct FontMetrics { float ascent = 0, descent = 0, line_height = 0; };

/// Line metrics for text layout (matches C# FontLineMetrics).
struct FontLineMetrics {
    float line_height = 0;
    float baseline = 0;
};

/// Text metrics. A platform connector supplies one that matches what its renderer draws.
class ITextMeasurer {
public:
    virtual ~ITextMeasurer() = default;
    virtual std::string name() const = 0;
    virtual float width(std::string_view utf8, const TextStyle& style) const = 0;
    virtual FontMetrics metrics(const TextStyle& style) const = 0;
    /// Caret x-stops before every byte index plus the end position (utf8.size() + 1 entries, DIPs).
    /// Continuation bytes of a multi-byte UTF-8 codepoint share the start stop of that codepoint.
    virtual std::vector<float> caret_stops(std::string_view utf8, const TextStyle& style) const;
    virtual FontLineMetrics font_line_metrics(const TextStyle& style) const {
        auto m = metrics(style);
        return {m.line_height > 0 ? m.line_height : style.size * 1.25f, m.ascent > 0 ? m.ascent : style.size};
    }
};

/// A measurer that can shape a single run with OpenType features, language and direction.
class IShapedTextMeasurer : public ITextMeasurer {
public:
    /// Advance width of one unwrapped run, shaped as rendered; negative when unsupported.
    virtual float measure_run(std::string_view text, const std::string& family, float size,
                              bool bold, bool italic, bool rtl,
                              const std::string& features, const std::string& language) const = 0;
};

/// Character-class estimates: the headless default (tests, tools).
class EstimatedTextMeasurer final : public ITextMeasurer {
public:
    std::string name() const override { return "estimated"; }
    float width(std::string_view utf8, const TextStyle& style) const override;
    FontMetrics metrics(const TextStyle& style) const override;
    std::vector<float> caret_stops(std::string_view utf8, const TextStyle& style) const override;
};

class TextMeasurement {
public:
    static ITextMeasurer& current();
    static void set_current(std::shared_ptr<ITextMeasurer> m);
    /// Called by PlatformServices when the connector changes.
    static void on_platform_changed();
    static void clear_cache();
    static float width(std::string_view utf8, const TextStyle& s) { return current().width(utf8, s); }
    static FontMetrics metrics(const TextStyle& s) { return current().metrics(s); }
    static FontLineMetrics line_metrics(const TextStyle& s) { return current().font_line_metrics(s); }
    static std::vector<float> caret_stops(std::string_view utf8, const TextStyle& s) { return current().caret_stops(utf8, s); }
};

} // namespace iui
