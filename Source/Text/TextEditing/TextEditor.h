//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "UiUi/Text/TextInput/TextInput.h"
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace uiui::detail {
// Invalid UTF-8 becomes U+FFFD, and an unpaired surrogate too.
std::u16string utf16FromUTF8(std::string_view text);

std::string utf8FromUTF16(std::u16string_view text);

// Text being edited: its selection, the composition of an input method, and how keys move and erase. It
// knows nothing of how the text is drawn. The selection has an anchor, where it began, and a head, where
// the caret is.
class TextEditor final {
    public:
    enum class Unit { Character, Word, Everything };

    // Whether an offset lies between two characters as a person counts them, for which an accented letter or
    // a flag is one. The view answers it from its layout; by default only surrogate pairs hold together.
    std::function<bool(size_t)> isBoundary;

    const std::u16string &text() const {
        return text_;
    }

    // The caret goes to the end.
    void setText(std::u16string text);

    size_t anchor() const {
        return anchor_;
    }

    size_t head() const {
        return head_;
    }

    TextRange selection() const;

    // Offsets past the end stop at it. A composition ends.
    void select(size_t anchor, size_t head);

    const std::optional<TextRange> &markedRange() const {
        return marked_;
    }

    void insert(std::u16string_view text);

    void setMarkedText(std::u16string_view text, TextRange selection);

    void unmark() {
        marked_.reset();
    }

    // Erases the selection or, without one, a unit before (-1) or after (1) the caret. Returns whether
    // anything was erased.
    bool erase(int direction, Unit unit);

    // The offset a unit before (-1) or after (1) another.
    size_t offset(size_t from, int direction, Unit unit) const;

    // The word at an offset, or the run of spaces or punctuation there.
    TextRange wordAt(size_t offset) const;

    private:
    enum class Kind { Word, Space, Other };

    Kind kindAt(size_t index) const;

    void replace(TextRange range, std::u16string_view text);

    std::u16string text_;
    size_t anchor_ = 0;
    size_t head_ = 0;
    std::optional<TextRange> marked_;
};
} // namespace uiui::detail
