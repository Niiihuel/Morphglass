//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Text/TextEditing/TextEditor.h"
#include "Source/Text/TextEditing/TextSearch.h"
#include <algorithm>
#include <cstdint>
#include <utility>

namespace morphglass::detail {
namespace {
constexpr char16_t replacement = 0xFFFD;

bool isHighSurrogate(char16_t unit) {
    return unit >= 0xD800 && unit <= 0xDBFF;
}

bool isLowSurrogate(char16_t unit) {
    return unit >= 0xDC00 && unit <= 0xDFFF;
}

bool isSpace(char16_t unit) {
    return unit <= 0x20 || unit == 0xA0 || (unit >= 0x2000 && unit <= 0x200A) || unit == 0x202F ||
           unit == 0x205F || unit == 0x3000;
}

bool isApostrophe(char16_t unit) {
    return unit == '\'' || unit == 0x2019;
}
} // namespace

// shortcut: text written without spaces (Chinese, Japanese, Thai) counts as one word until punctuation; ask
// the platform's segmenter through Typeset when TextView needs better.
bool isWordUnit(char16_t unit) {
    if (unit < 0x80) {
        return (unit >= '0' && unit <= '9') || (unit >= 'A' && unit <= 'Z') || (unit >= 'a' && unit <= 'z') ||
               unit == '_';
    }
    const bool latinPunctuation = unit <= 0xBF && unit != 0xAA && unit != 0xB5 && unit != 0xBA;
    const bool generalPunctuation = unit >= 0x2010 && unit <= 0x206F;
    const bool wideASCIIPunctuation =
        (unit >= 0xFF01 && unit <= 0xFF0F) || (unit >= 0xFF1A && unit <= 0xFF20);
    const bool cjkPunctuation = unit >= 0x3001 && unit <= 0x303F && unit != 0x3005;
    return !isSpace(unit) && !latinPunctuation && unit != 0xD7 && unit != 0xF7 && !generalPunctuation &&
           !wideASCIIPunctuation && !cjkPunctuation;
}

std::u16string utf16FromUTF8(std::string_view text) {
    std::u16string result;
    result.reserve(text.size());
    for (size_t index = 0; index < text.size();) {
        const auto lead = static_cast<uint8_t>(text[index]);
        const size_t length = lead < 0x80         ? 1
                              : (lead >> 5) == 6  ? 2
                              : (lead >> 4) == 14 ? 3
                              : (lead >> 3) == 30 ? 4
                                                  : 0;
        uint32_t scalar = length == 1 ? lead : length == 0 ? 0 : lead & (0x7Fu >> length);
        size_t read = 1;
        while (read < length && index + read < text.size() &&
               (static_cast<uint8_t>(text[index + read]) & 0xC0) == 0x80) {
            scalar = scalar << 6 | (static_cast<uint8_t>(text[index + read]) & 0x3F);
            ++read;
        }
        constexpr uint32_t smallest[] = {0, 0, 0x80, 0x800, 0x10000};
        index += read;
        if (length == 0 || read < length || scalar < smallest[length] || scalar > 0x10FFFF ||
            (scalar >= 0xD800 && scalar <= 0xDFFF)) {
            result.push_back(replacement);
        } else if (scalar >= 0x10000) {
            result.push_back(static_cast<char16_t>(0xD800 + ((scalar - 0x10000) >> 10)));
            result.push_back(static_cast<char16_t>(0xDC00 + ((scalar - 0x10000) & 0x3FF)));
        } else {
            result.push_back(static_cast<char16_t>(scalar));
        }
    }
    return result;
}

std::string utf8FromUTF16(std::u16string_view text) {
    std::string result;
    result.reserve(text.size());
    for (size_t index = 0; index < text.size(); ++index) {
        uint32_t scalar = text[index];
        if (isHighSurrogate(text[index]) && index + 1 < text.size() && isLowSurrogate(text[index + 1])) {
            scalar = 0x10000 + ((scalar - 0xD800) << 10) + (text[++index] - 0xDC00u);
        } else if (scalar >= 0xD800 && scalar <= 0xDFFF) {
            scalar = replacement;
        }
        if (scalar < 0x80) {
            result.push_back(static_cast<char>(scalar));
            continue;
        }
        const int trailing = scalar < 0x800 ? 1 : scalar < 0x10000 ? 2 : 3;
        const uint32_t mark = trailing == 1 ? 0xC0 : trailing == 2 ? 0xE0 : 0xF0;
        result.push_back(static_cast<char>(mark | scalar >> (6 * trailing)));
        for (int shift = trailing - 1; shift >= 0; --shift) {
            result.push_back(static_cast<char>(0x80 | ((scalar >> (6 * shift)) & 0x3F)));
        }
    }
    return result;
}

void TextEditor::setText(std::u16string text) {
    text_ = std::move(text);
    anchor_ = head_ = text_.size();
    marked_.reset();
    edit_.reset();
    undo_->removeAllActions();
}

std::string TextEditor::textInRange(TextRange range) const {
    const size_t start = std::min(range.location, text_.size());
    return utf8FromUTF16(std::u16string_view(text_).substr(start, range.length));
}

TextRange TextEditor::selection() const {
    return {std::min(anchor_, head_), std::max(anchor_, head_) - std::min(anchor_, head_)};
}

void TextEditor::select(size_t anchor, size_t head) {
    anchor_ = std::min(anchor, text_.size());
    head_ = std::min(head, text_.size());
    marked_.reset();
    edit_.reset();
}

void TextEditor::remember(TextRange range, std::u16string_view text) {
    const std::u16string_view removed(text_.data() + range.location, range.length);
    if (edit_) {
        const size_t end = edit_->location + edit_->inserted.size();
        // A composition changes what it has inserted.
        if (marked_ && range.location >= edit_->location && range.end() <= end) {
            edit_->inserted.replace(range.location - edit_->location, range.length, text);
            return;
        }
        const bool endsLine = edit_->inserted.ends_with(u'\n');
        if (range.length == 0 && range.location == end && !edit_->inserted.empty() && !endsLine) {
            edit_->inserted.append(text);
            return;
        }
        if (text.empty() && edit_->inserted.empty()) {
            if (range.end() == edit_->location) {
                edit_->removed.insert(0, removed);
                edit_->location = range.location;
                return;
            }
            if (range.location == edit_->location) {
                edit_->removed.append(removed);
                return;
            }
        }
    }
    if (removed.empty() && text.empty()) {
        return;
    }
    edit_ =
        std::make_shared<Edit>(range.location, std::u16string(removed), std::u16string(text), anchor_, head_);
    registerEdit(edit_, true);
}

void TextEditor::registerEdit(const std::shared_ptr<Edit> &edit, bool undoes) {
    undo_->registerUndo([this, edit, undoes, alive = std::weak_ptr(alive_)] {
        if (!alive.expired()) {
            apply(edit, undoes);
        }
    });
}

void TextEditor::apply(const std::shared_ptr<Edit> &edit, bool undoes) {
    const auto &from = undoes ? edit->inserted : edit->removed;
    const auto &to = undoes ? edit->removed : edit->inserted;
    text_.replace(edit->location, from.size(), to);
    // Undoing brings the selection back too.
    anchor_ = undoes ? edit->anchor : edit->location + to.size();
    head_ = undoes ? edit->head : anchor_;
    marked_.reset();
    edit_.reset();
    registerEdit(edit, !undoes);
    if (didUndo) {
        didUndo();
    }
}

void TextEditor::replace(TextRange range, std::u16string_view text) {
    remember(range, text);
    text_.replace(range.location, range.length, text);
    anchor_ = head_ = range.location + text.size();
    marked_.reset();
}

void TextEditor::insert(std::u16string_view text) {
    replace(marked_.value_or(selection()), text);
}

void TextEditor::setMarkedText(std::u16string_view text, TextRange selection) {
    const auto range = marked_.value_or(this->selection());
    replace(range, text);
    if (!text.empty()) {
        marked_ = TextRange{range.location, text.size()};
        anchor_ = range.location + std::min(selection.location, text.size());
        head_ = range.location + std::min(selection.end(), text.size());
    }
}

bool TextEditor::erase(int direction, Unit unit) {
    auto range = selection();
    if (range.length == 0) {
        const size_t other = offset(head_, direction, unit);
        range = {std::min(head_, other), std::max(head_, other) - std::min(head_, other)};
    }
    if (range.length == 0) {
        return false;
    }
    replace(range, {});
    return true;
}

size_t TextEditor::offset(size_t from, int direction, Unit unit) const {
    size_t index = std::min(from, text_.size());
    if (unit == Unit::Everything) {
        return direction < 0 ? 0 : text_.size();
    }
    if (unit == Unit::Word) {
        // To the end of the word ahead, or to the beginning of the one behind.
        const auto ahead = [&] { return direction < 0 ? index - 1 : index; };
        const auto canMove = [&] { return direction < 0 ? index > 0 : index < text_.size(); };
        while (canMove() && kindAt(ahead()) != Kind::Word) {
            index += static_cast<size_t>(direction);
        }
        while (canMove() && kindAt(ahead()) == Kind::Word) {
            index += static_cast<size_t>(direction);
        }
        return index;
    }
    while (direction < 0 ? index > 0 : index < text_.size()) {
        index += static_cast<size_t>(direction);
        const bool insidePair = index > 0 && index < text_.size() && isHighSurrogate(text_[index - 1]) &&
                                isLowSurrogate(text_[index]);
        if (!insidePair && (index == 0 || index == text_.size() || !isBoundary || isBoundary(index))) {
            break;
        }
    }
    return index;
}

TextEditor::Kind TextEditor::kindAt(size_t index) const {
    const char16_t unit = text_[index];
    // "don't" is one word, and quotes are not part of the word they surround.
    if (isWordUnit(unit) || (isApostrophe(unit) && index > 0 && index + 1 < text_.size() &&
                             isWordUnit(text_[index - 1]) && isWordUnit(text_[index + 1]))) {
        return Kind::Word;
    }
    return isSpace(unit) ? Kind::Space : Kind::Other;
}

TextRange TextEditor::wordAt(size_t offset) const {
    if (text_.empty()) {
        return {};
    }
    size_t start = std::min(offset, text_.size() - 1);
    // At the end of a word, that word.
    if (kindAt(start) != Kind::Word && offset > 0 && kindAt(offset - 1) == Kind::Word) {
        start = offset - 1;
    }
    const Kind kind = kindAt(start);
    size_t end = start + 1;
    while (start > 0 && kindAt(start - 1) == kind) {
        --start;
    }
    while (end < text_.size() && kindAt(end) == kind) {
        ++end;
    }
    return {start, end - start};
}
} // namespace morphglass::detail
