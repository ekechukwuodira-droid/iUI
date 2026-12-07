// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/window/document_prompts.hpp"
#include "iui/core/window/message_dialog.hpp"
#include "iui/core/window/window.hpp"

namespace iui {

namespace {
/// A message's first line is its heading; the rest is the detail under it.
void split_message(const std::string& text, std::string& heading, std::string& body) {
    const auto nl = text.find('\n');
    heading = nl == std::string::npos ? text : text.substr(0, nl);
    body = nl == std::string::npos ? std::string() : text.substr(nl + 1);
    while (!body.empty() && (body.front() == '\n' || body.front() == '\r')) body.erase(0, 1);
}
} // namespace

SaveChoice DocumentPrompts::ask_to_save(const Window& owner, const std::string& app_name, const std::string& document_name) {
    if (owner.handle() == 0 && !MessageDialog::responder()) return SaveChoice::Cancel;
    MessageDialogOptions o;
    o.caption = app_name;
    o.heading = "Save changes to \xE2\x80\x9C" + document_name + "\xE2\x80\x9D?";
    o.body = "Your changes will be lost if you don't save them.";
    o.icon = MessageIconKind::Warning;
    o.buttons = {"Save", "Don't Save", "Cancel"};
    o.default_button = 0;
    o.cancel_button = 2;
    switch (MessageDialog::show(const_cast<Window&>(owner), o)) {
        case 0: return SaveChoice::Save;
        case 1: return SaveChoice::DontSave;
        default: return SaveChoice::Cancel;
    }
}

bool DocumentPrompts::confirm(const Window& owner, const std::string& app_name, const std::string& text) {
    if (owner.handle() == 0 && !MessageDialog::responder()) return false;
    MessageDialogOptions o;
    o.caption = app_name;
    split_message(text, o.heading, o.body);
    o.icon = MessageIconKind::Question;
    o.buttons = {"Yes", "No"};
    o.default_button = 0;
    o.cancel_button = 1;
    return MessageDialog::show(const_cast<Window&>(owner), o) == 0;
}

void DocumentPrompts::show_error(const Window& owner, const std::string& app_name, const std::string& text) {
    if (owner.handle() == 0 && !MessageDialog::responder()) return;
    MessageDialogOptions o;
    o.caption = app_name;
    split_message(text, o.heading, o.body);
    o.icon = MessageIconKind::Error;
    o.buttons = {"OK"};
    MessageDialog::show(const_cast<Window&>(owner), o);
}

std::optional<std::string> FileDialogService::open_file(std::string_view legacy_filter, const std::string& title) const {
    auto& b = PlatformServices::file_dialogs();
    b.set_owner(owner);
    return b.open_file(FileFilter::parse(legacy_filter), title);
}

std::optional<std::string> FileDialogService::save_file(const std::string& suggested_name, std::string_view legacy_filter,
                                                        const std::string& default_ext, const std::string& title) const {
    auto& b = PlatformServices::file_dialogs();
    b.set_owner(owner);
    return b.save_file(suggested_name, FileFilter::parse(legacy_filter), default_ext, title);
}

std::vector<std::string> FileDialogService::open_files(std::string_view legacy_filter, const std::string& title) const {
    auto& b = PlatformServices::file_dialogs();
    b.set_owner(owner);
    return b.open_files(FileFilter::parse(legacy_filter), title);
}

} // namespace iui
