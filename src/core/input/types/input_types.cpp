// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/input/types/input_types.hpp"
#include <algorithm>
#include <cctype>
#include <utility>

namespace iui {

namespace {

std::string to_lower_ascii(std::string_view sv) {
    std::string out(sv.size(), '\0');
    for (std::size_t i = 0; i < sv.size(); ++i)
        out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(sv[i])));
    return out;
}

std::string_view trim_view(std::string_view sv) {
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.front()))) sv.remove_prefix(1);
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.back()))) sv.remove_suffix(1);
    return sv;
}

bool starts_with_icase(std::string_view sv, std::string_view prefix) {
    if (sv.size() < prefix.size()) return false;
    for (std::size_t i = 0; i < prefix.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(sv[i])) != std::tolower(static_cast<unsigned char>(prefix[i])))
            return false;
    }
    return true;
}

struct KeyEntry { Keys key; const char* display; const char* enum_name; };

constexpr KeyEntry kKeyTable[] = {
    {Keys::Back, "Backspace", "Back"}, {Keys::Tab, "Tab", "Tab"}, {Keys::Enter, "Enter", "Enter"},
    {Keys::Shift, "Shift", "Shift"}, {Keys::Control, "Control", "Control"}, {Keys::Alt, "Alt", "Alt"},
    {Keys::Pause, "Pause", "Pause"}, {Keys::CapsLock, "CapsLock", "CapsLock"},
    {Keys::Escape, "Esc", "Escape"}, {Keys::Space, "Space", "Space"},
    {Keys::PageUp, "PgUp", "PageUp"}, {Keys::PageDown, "PgDn", "PageDown"},
    {Keys::End, "End", "End"}, {Keys::Home, "Home", "Home"},
    {Keys::Left, "Left", "Left"}, {Keys::Up, "Up", "Up"}, {Keys::Right, "Right", "Right"}, {Keys::Down, "Down", "Down"},
    {Keys::Insert, "Ins", "Insert"}, {Keys::Delete, "Del", "Delete"},
    {Keys::D0, "0", "D0"}, {Keys::D1, "1", "D1"}, {Keys::D2, "2", "D2"}, {Keys::D3, "3", "D3"}, {Keys::D4, "4", "D4"},
    {Keys::D5, "5", "D5"}, {Keys::D6, "6", "D6"}, {Keys::D7, "7", "D7"}, {Keys::D8, "8", "D8"}, {Keys::D9, "9", "D9"},
    {Keys::A, "A", "A"}, {Keys::B, "B", "B"}, {Keys::C, "C", "C"}, {Keys::D, "D", "D"}, {Keys::E, "E", "E"},
    {Keys::F, "F", "F"}, {Keys::G, "G", "G"}, {Keys::H, "H", "H"}, {Keys::I, "I", "I"}, {Keys::J, "J", "J"},
    {Keys::K, "K", "K"}, {Keys::L, "L", "L"}, {Keys::M, "M", "M"}, {Keys::N, "N", "N"}, {Keys::O, "O", "O"},
    {Keys::P, "P", "P"}, {Keys::Q, "Q", "Q"}, {Keys::R, "R", "R"}, {Keys::S, "S", "S"}, {Keys::T, "T", "T"},
    {Keys::U, "U", "U"}, {Keys::V, "V", "V"}, {Keys::W, "W", "W"}, {Keys::X, "X", "X"}, {Keys::Y, "Y", "Y"},
    {Keys::Z, "Z", "Z"},
    {Keys::Apps, "Apps", "Apps"},
    {Keys::NumPad0, "Num 0", "NumPad0"}, {Keys::NumPad1, "Num 1", "NumPad1"}, {Keys::NumPad2, "Num 2", "NumPad2"},
    {Keys::NumPad3, "Num 3", "NumPad3"}, {Keys::NumPad4, "Num 4", "NumPad4"}, {Keys::NumPad5, "Num 5", "NumPad5"},
    {Keys::NumPad6, "Num 6", "NumPad6"}, {Keys::NumPad7, "Num 7", "NumPad7"}, {Keys::NumPad8, "Num 8", "NumPad8"},
    {Keys::NumPad9, "Num 9", "NumPad9"},
    {Keys::Multiply, "Num *", "Multiply"}, {Keys::Add, "Num +", "Add"}, {Keys::Subtract, "Num -", "Subtract"},
    {Keys::Decimal, "Num .", "Decimal"}, {Keys::Divide, "Num /", "Divide"},
    {Keys::F1, "F1", "F1"}, {Keys::F2, "F2", "F2"}, {Keys::F3, "F3", "F3"}, {Keys::F4, "F4", "F4"},
    {Keys::F5, "F5", "F5"}, {Keys::F6, "F6", "F6"}, {Keys::F7, "F7", "F7"}, {Keys::F8, "F8", "F8"},
    {Keys::F9, "F9", "F9"}, {Keys::F10, "F10", "F10"}, {Keys::F11, "F11", "F11"}, {Keys::F12, "F12", "F12"},
    {Keys::F13, "F13", "F13"}, {Keys::F14, "F14", "F14"}, {Keys::F15, "F15", "F15"}, {Keys::F16, "F16", "F16"},
    {Keys::F17, "F17", "F17"}, {Keys::F18, "F18", "F18"}, {Keys::F19, "F19", "F19"}, {Keys::F20, "F20", "F20"},
    {Keys::F21, "F21", "F21"}, {Keys::F22, "F22", "F22"}, {Keys::F23, "F23", "F23"}, {Keys::F24, "F24", "F24"},
    {Keys::OemSemicolon, ";", "OemSemicolon"}, {Keys::OemPlus, "=", "OemPlus"}, {Keys::OemComma, ",", "OemComma"},
    {Keys::OemMinus, "-", "OemMinus"}, {Keys::OemPeriod, ".", "OemPeriod"}, {Keys::OemQuestion, "/", "OemQuestion"},
    {Keys::OemTilde, "`", "OemTilde"}, {Keys::OemOpenBrackets, "[", "OemOpenBrackets"},
    {Keys::OemPipe, "\\", "OemPipe"}, {Keys::OemCloseBrackets, "]", "OemCloseBrackets"},
    {Keys::OemQuotes, "'", "OemQuotes"}, {Keys::OemBackslash, "\\", "OemBackslash"}
};

bool try_parse_key(std::string_view text, Keys& key) {
    std::string lower = to_lower_ascii(text);
    if (lower == "+") { key = Keys::Add; return true; }
    if (lower == "return") { key = Keys::Enter; return true; }
    for (const auto& entry : kKeyTable) {
        if (to_lower_ascii(entry.display) == lower || to_lower_ascii(entry.enum_name) == lower) {
            key = entry.key;
            return true;
        }
    }
    return false;
}

} // namespace

std::string KeyGesture::key_name(Keys key) {
    for (const auto& entry : kKeyTable) {
        if (entry.key == key) return entry.display;
    }
    return "None";
}

std::string KeyGesture::to_string() const {
    std::string out;
    if (has_flag(modifiers, ModifierKeys::Control)) out += "Ctrl+";
    if (has_flag(modifiers, ModifierKeys::Shift)) out += "Shift+";
    if (has_flag(modifiers, ModifierKeys::Alt)) out += "Alt+";
    if (has_flag(modifiers, ModifierKeys::Windows)) out += "Win+";
    out += key_name(key);
    return out;
}

bool KeyGesture::try_parse(std::string_view text, KeyGesture& out) {
    out = {};
    std::string_view rest = trim_view(text);
    if (rest.empty()) return false;

    static constexpr std::pair<std::string_view, ModifierKeys> kPrefixes[] = {
        {"Ctrl+", ModifierKeys::Control}, {"Control+", ModifierKeys::Control},
        {"Shift+", ModifierKeys::Shift}, {"Alt+", ModifierKeys::Alt},
        {"Win+", ModifierKeys::Windows}, {"Windows+", ModifierKeys::Windows}
    };

    ModifierKeys mods = ModifierKeys::None;
    while (true) {
        bool matched = false;
        for (auto [prefix, flag] : kPrefixes) {
            if (rest.size() > prefix.size() && starts_with_icase(rest, prefix)) {
                mods |= flag;
                rest.remove_prefix(prefix.size());
                rest = trim_view(rest);
                matched = true;
                break;
            }
        }
        if (!matched) break;
    }

    Keys key = Keys::None;
    if (!try_parse_key(trim_view(rest), key) || key == Keys::None) return false;
    out = KeyGesture(key, mods);
    return true;
}

std::optional<KeyGesture> KeyGesture::parse(std::string_view text) {
    KeyGesture g;
    if (try_parse(text, g)) return g;
    return std::nullopt;
}

} // namespace iui
