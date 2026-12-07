// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#pragma once
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "iui/core/controls/overlays/overlays.hpp"
#include "iui/core/controls/text/text_box.hpp"
#include "iui/core/platform/platform.hpp"

namespace iui::publishing {

/// One misspelled word: UTF-8 byte start and length in the checked text, and the word itself.
struct Misspelling {
    int start = 0;
    int length = 0;
    std::string word;
};

/// Spell checker combining ISystemSpellChecker with shared word-list dictionaries (Igbo, Yoruba, Hausa, etc.).
class SpellChecker {
public:
    static SpellChecker& instance();

    static std::string dictionary_folder();
    static bool uses_word_list(std::string_view tag);
    static std::string language_for(std::string_view frame_language);
    static std::vector<Misspelling> words(std::string_view utf8);

    bool can_check(std::string_view tag);
    std::string why_not(std::string_view tag) const;
    std::vector<Misspelling> check(std::string_view utf8, std::string_view tag);
    std::vector<std::string> suggest(std::string_view word, std::string_view tag);
    void ignore(std::string_view word, std::string_view tag);
    void add(std::string_view word, std::string_view tag);

    /// Words that are correct in every language and never flagged (an application's or organisation's own names, a
    /// product's terms). Matching ignores case and a possessive 's; the list lives for the process.
    void add_known_words(const std::vector<std::string>& words);
    bool is_known_word(std::string_view word) const;

    /// Test helper: injects in-memory words for a language tag without touching disk.
    void add_memory_word(std::string_view word, std::string_view tag);

private:
    static std::string normal_tag(std::string_view tag);
    static std::string norm_word(std::string_view w);
    static int edit_distance(std::string_view a, std::string_view b, int limit);
    std::unordered_set<std::string>& ignored_of(std::string_view tag);
    std::unordered_set<std::string>& words_of(std::string_view tag);
    std::vector<Misspelling> check_with_list(std::string_view utf8, std::string_view tag);
    static std::vector<std::string> nearest(std::string_view word, const std::unordered_set<std::string>& dict, int max_results);

    std::unordered_map<std::string, std::unordered_set<std::string>> words_;
    std::unordered_map<std::string, std::unordered_set<std::string>> ignored_;
    std::unordered_set<std::string> known_;   // lower-case
};

/// Inline one-line spelling bar attached to a TextBox: shows first misspelling, suggestions, Ignore, and Add.
class SpellingBar final : public StackPanel {
public:
    SpellingBar();
    ~SpellingBar() override;

    Color text_color = 0xFFD6D6D6u;
    Color problem_color = 0xFFFF8A80u;

    const std::string& language() const { return language_; }
    void set_language(std::string lang);
    int problem_count() const { return problem_count_; }

    void attach(TextBox& box);
    void refresh();

private:
    void replace(const Misspelling& m, const std::string& with);
    void add_note(std::string text);
    void add_button(std::string text, std::function<void()> on_click);

    TextBox* box_ = nullptr;
    int box_conn_ = 0;
    std::string language_;
    int problem_count_ = 0;
};

} // namespace iui::publishing
