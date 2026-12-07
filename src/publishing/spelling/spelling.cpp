// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/publishing/spelling/spelling.hpp"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include "iui/core/controls/basic/basic.hpp"

namespace iui::publishing {

namespace {
std::string to_lower_ascii(std::string_view sv) {
    std::string out(sv.size(), '\0');
    for (std::size_t i = 0; i < sv.size(); ++i)
        out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(sv[i])));
    return out;
}

int decode_utf8(std::string_view s, std::size_t i, char32_t& cp) {
    unsigned char b = static_cast<unsigned char>(s[i]);
    cp = b; int len = 1;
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

bool is_unicode_letter(char32_t cp) {
    if (cp < 128) return std::isalpha(static_cast<int>(cp)) != 0;
    return (cp >= 0x00C0 && cp <= 0x02AF) || (cp >= 0x1E00 && cp <= 0x1EFF) ||
           (cp >= 0x0370 && cp <= 0x052F) || (cp >= 0x0600 && cp <= 0x06FF);
}

bool is_combining_mark(char32_t cp) {
    return (cp >= 0x0300 && cp <= 0x036F) || (cp >= 0x1AB0 && cp <= 0x1AFF) || (cp >= 0x1DC0 && cp <= 0x1DFF);
}

bool is_word_cp(char32_t cp) {
    return is_unicode_letter(cp) || is_combining_mark(cp) || cp == '\'' || cp == 0x2019;
}
} // namespace

SpellChecker& SpellChecker::instance() {
    static SpellChecker inst;
    return inst;
}

std::string SpellChecker::dictionary_folder() {
    const char* appdata = std::getenv("APPDATA");
    std::filesystem::path base = appdata ? std::filesystem::path(appdata) : std::filesystem::temp_directory_path();
    return (base / "Luminiz" / "iSuite" / "dictionaries").string();
}

bool SpellChecker::uses_word_list(std::string_view tag) {
    std::string k = normal_tag(tag);
    return k == "ig" || k == "yo" || k == "ha";
}

std::string SpellChecker::language_for(std::string_view frame_language) {
    bool blank = std::all_of(frame_language.begin(), frame_language.end(), [](unsigned char c) { return std::isspace(c) != 0; });
    return blank ? "en-US" : std::string(frame_language);
}

std::string SpellChecker::normal_tag(std::string_view tag) {
    auto dash = tag.find('-');
    return to_lower_ascii(dash == std::string_view::npos ? tag : tag.substr(0, dash));
}

std::string SpellChecker::norm_word(std::string_view w) { return to_lower_ascii(w); }

std::unordered_set<std::string>& SpellChecker::ignored_of(std::string_view tag) {
    return ignored_[normal_tag(tag)];
}

std::unordered_set<std::string>& SpellChecker::words_of(std::string_view tag) {
    std::string k = normal_tag(tag);
    auto it = words_.find(k);
    if (it != words_.end()) return it->second;
    auto& set = words_[k];
    std::filesystem::path p = std::filesystem::path(dictionary_folder()) / (k + ".txt");
    std::ifstream ifs(p);
    std::string line;
    while (std::getline(ifs, line)) {
        while (!line.empty() && std::isspace(static_cast<unsigned char>(line.back()))) line.pop_back();
        std::size_t s = 0;
        while (s < line.size() && std::isspace(static_cast<unsigned char>(line[s]))) ++s;
        if (s < line.size() && line[s] != '#') set.insert(norm_word(std::string_view(line).substr(s)));
    }
    return set;
}

bool SpellChecker::can_check(std::string_view tag) {
    if (uses_word_list(tag)) return !words_of(tag).empty();
    auto* sys = PlatformServices::system_spelling();
    return sys && sys->is_available(std::string(tag));
}

std::string SpellChecker::why_not(std::string_view tag) const {
    if (uses_word_list(tag)) {
        return "There is no word list for this language yet. Put one word per line in " +
               (std::filesystem::path(dictionary_folder()) / (normal_tag(tag) + ".txt")).string() +
               " (or use Add to dictionary while checking), and spelling will use it.";
    }
    return "This system has no spelling dictionary for this language. Install one in the system language settings.";
}

std::vector<Misspelling> SpellChecker::words(std::string_view utf8) {
    std::vector<Misspelling> out;
    std::size_t i = 0;
    while (i < utf8.size()) {
        char32_t cp = 0;
        int len = decode_utf8(utf8, i, cp);
        if (!is_unicode_letter(cp)) { i += static_cast<std::size_t>(len); continue; }
        std::size_t start = i;
        bool has_digit = false;
        while (i < utf8.size()) {
            char32_t c2 = 0;
            int l2 = decode_utf8(utf8, i, c2);
            if (c2 < 128 && std::isdigit(static_cast<int>(c2))) { has_digit = true; i += static_cast<std::size_t>(l2); continue; }
            if (!is_word_cp(c2)) break;
            i += static_cast<std::size_t>(l2);
        }
        std::size_t end = i;
        while (end > start && utf8[end - 1] == '\'') --end;
        if (end > start && !has_digit) {
            out.push_back({static_cast<int>(start), static_cast<int>(end - start), std::string(utf8.substr(start, end - start))});
        }
    }
    return out;
}

std::vector<Misspelling> SpellChecker::check_with_list(std::string_view utf8, std::string_view tag) {
    const auto& dict = words_of(tag);
    std::vector<Misspelling> out;
    if (dict.empty()) return out;
    for (const auto& w : words(utf8)) {
        if (w.length > 1 && !dict.count(norm_word(w.word))) out.push_back(w);
    }
    return out;
}

std::vector<Misspelling> SpellChecker::check(std::string_view utf8, std::string_view tag) {
    if (utf8.empty()) return {};
    const auto& ign = ignored_of(tag);
    const auto& custom = words_of(tag);
    std::vector<Misspelling> raw;
    if (uses_word_list(tag)) {
        raw = check_with_list(utf8, tag);
    } else if (auto* sys = PlatformServices::system_spelling(); sys && sys->is_available(std::string(tag))) {
        for (auto [start, len] : sys->check(std::string(tag), std::string(utf8))) {
            if (start >= 0 && start + len <= static_cast<int>(utf8.size())) {
                raw.push_back({start, len, std::string(utf8.substr(static_cast<std::size_t>(start), static_cast<std::size_t>(len)))});
            }
        }
    }
    std::vector<Misspelling> out;
    for (auto& m : raw) {
        if (!ign.count(m.word) && !custom.count(norm_word(m.word)) && !is_known_word(m.word)) out.push_back(std::move(m));
    }
    return out;
}

int SpellChecker::edit_distance(std::string_view a, std::string_view b, int limit) {
    std::vector<int> prev(b.size() + 1), cur(b.size() + 1);
    for (std::size_t j = 0; j <= b.size(); ++j) prev[j] = static_cast<int>(j);
    for (std::size_t i = 1; i <= a.size(); ++i) {
        cur[0] = static_cast<int>(i);
        int best = cur[0];
        for (std::size_t j = 1; j <= b.size(); ++j) {
            cur[j] = std::min({prev[j] + 1, cur[j - 1] + 1, prev[j - 1] + (a[i - 1] == b[j - 1] ? 0 : 1)});
            best = std::min(best, cur[j]);
        }
        if (best > limit) return limit + 1;
        std::swap(prev, cur);
    }
    return prev[b.size()];
}

std::vector<std::string> SpellChecker::nearest(std::string_view word, const std::unordered_set<std::string>& dict, int max_results) {
    std::string k = norm_word(word);
    std::vector<std::pair<int, std::string>> cands;
    for (const auto& w : dict) {
        if (std::abs(static_cast<int>(w.size()) - static_cast<int>(k.size())) > 2) continue;
        int d = edit_distance(k, w, 2);
        if (d <= 2) cands.emplace_back(d, w);
    }
    std::sort(cands.begin(), cands.end());
    std::vector<std::string> out;
    for (std::size_t i = 0; i < cands.size() && static_cast<int>(out.size()) < max_results; ++i)
        out.push_back(cands[i].second);
    return out;
}

std::vector<std::string> SpellChecker::suggest(std::string_view word, std::string_view tag) {
    if (uses_word_list(tag)) return nearest(word, words_of(tag), 6);
    if (auto* sys = PlatformServices::system_spelling(); sys && sys->is_available(std::string(tag)))
        return sys->suggest(std::string(tag), std::string(word), 8);
    return {};
}

void SpellChecker::ignore(std::string_view word, std::string_view tag) {
    ignored_of(tag).insert(std::string(word));
}

void SpellChecker::add_known_words(const std::vector<std::string>& words) {
    for (const auto& w : words)
        if (!w.empty()) known_.insert(norm_word(w));
}

bool SpellChecker::is_known_word(std::string_view word) const {
    if (known_.empty() || word.empty()) return false;
    std::string k = norm_word(word);
    if (known_.count(k)) return true;
    // A possessive: iDraw's, iDraw’s.
    if (k.size() > 2 && k.compare(k.size() - 2, 2, "'s") == 0) return known_.count(k.substr(0, k.size() - 2)) != 0;
    if (k.size() > 4 && k.compare(k.size() - 4, 4, "\xE2\x80\x99s") == 0) return known_.count(k.substr(0, k.size() - 4)) != 0;
    return false;
}

void SpellChecker::add_memory_word(std::string_view word, std::string_view tag) {
    words_of(tag).insert(norm_word(word));
}

void SpellChecker::add(std::string_view word, std::string_view tag) {
    words_of(tag).insert(norm_word(word));
    try {
        std::filesystem::create_directories(dictionary_folder());
        std::ofstream ofs(std::filesystem::path(dictionary_folder()) / (normal_tag(tag) + ".txt"), std::ios::app | std::ios::binary);
        ofs << word << "\n";
    } catch (...) {}
}

// ----------------------------------------------------------------------------- SpellingBar

SpellingBar::SpellingBar() : StackPanel(StackPanel::Orientation::Horizontal, 6.f), language_(SpellChecker::language_for("")) {}

SpellingBar::~SpellingBar() {
    if (box_ && box_conn_ != 0) box_->text_changed.disconnect(box_conn_);
}

void SpellingBar::set_language(std::string lang) {
    language_ = SpellChecker::language_for(lang);
    refresh();
}

void SpellingBar::attach(TextBox& box) {
    if (box_ && box_conn_ != 0) box_->text_changed.disconnect(box_conn_);
    box_ = &box;
    box_conn_ = box_->text_changed.connect([this] { refresh(); });
    refresh();
}

void SpellingBar::add_note(std::string text) {
    auto tv = std::make_unique<TextVisual>(std::move(text));
    tv->set_font_size(12.f);
    tv->set_foreground(text_color);
    add_child(std::move(tv));
}

void SpellingBar::add_button(std::string text, std::function<void()> on_click) {
    auto b = std::make_unique<Button>(std::move(text));
    b->set_height(22.f);
    b->clicked.connect(std::move(on_click));
    add_child(std::move(b));
}

void SpellingBar::replace(const Misspelling& m, const std::string& with) {
    if (!box_) return;
    const std::string& t = box_->text();
    if (m.start < 0 || m.start + m.length > static_cast<int>(t.size()) ||
        t.substr(static_cast<std::size_t>(m.start), static_cast<std::size_t>(m.length)) != m.word) {
        refresh();
        return;
    }
    std::string next = t.substr(0, static_cast<std::size_t>(m.start)) + with + t.substr(static_cast<std::size_t>(m.start + m.length));
    box_->set_text(std::move(next));
}

void SpellingBar::refresh() {
    clear_children();
    problem_count_ = 0;
    std::string text = box_ ? box_->text() : "";
    bool blank = std::all_of(text.begin(), text.end(), [](unsigned char c) { return std::isspace(c) != 0; });
    if (blank) { invalidate_measure(); invalidate_render(); return; }

    auto& checker = SpellChecker::instance();
    if (!checker.can_check(language_)) {
        add_note("Spelling: no dictionary for " + language_);
        invalidate_measure(); invalidate_render();
        return;
    }

    auto found = checker.check(text, language_);
    problem_count_ = static_cast<int>(found.size());
    if (found.empty()) {
        add_note("Spelling: no problems");
        invalidate_measure(); invalidate_render();
        return;
    }

    const Misspelling first = found.front();
    add_note(found.size() == 1 ? "Spelling:" : ("Spelling (" + std::to_string(found.size()) + "):"));
    auto bad = std::make_unique<TextVisual>(first.word);
    bad->set_font_size(12.f);
    bad->font_weight = FontWeight::SemiBold;
    bad->set_foreground(problem_color);
    add_child(std::move(bad));

    auto suggestions = checker.suggest(first.word, language_);
    for (std::size_t i = 0; i < suggestions.size() && i < 3; ++i) {
        std::string w = suggestions[i];
        add_button(w, [this, first, w] { replace(first, w); });
    }
    add_button("Ignore", [this, first] { SpellChecker::instance().ignore(first.word, language_); refresh(); });
    add_button("Add", [this, first] { SpellChecker::instance().add(first.word, language_); refresh(); });
    invalidate_measure();
    invalidate_render();
}

} // namespace iui::publishing
