//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Text/TextInput/TextInput.h"
#include "Morphglass/Events/UndoManager/UndoManager.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace morphglass::detail {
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

    // Called after an edit is undone or redone.
    std::function<void()> didUndo;

    const std::shared_ptr<UndoManager> &undoManager() const {
        return undo_;
    }

    const std::u16string &text() const {
        return text_;
    }

    // The caret goes to the end. The edits before it are forgotten.
    void setText(std::u16string text);

    // Offsets past the end stop at it.
    std::string textInRange(TextRange range) const;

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

    // What was typed, erased or composed without a pause is one edit.
    struct Edit {
        size_t location = 0;
        std::u16string removed;
        std::u16string inserted;
        size_t anchor = 0;
        size_t head = 0;
    };

    void remember(TextRange range, std::u16string_view text);

    void registerEdit(const std::shared_ptr<Edit> &edit, bool undoes);

    void apply(const std::shared_ptr<Edit> &edit, bool undoes);

    std::u16string text_;
    size_t anchor_ = 0;
    size_t head_ = 0;
    std::optional<TextRange> marked_;
    std::shared_ptr<UndoManager> undo_ = std::make_shared<UndoManager>();
    std::shared_ptr<Edit> edit_;
    // The undo manager may outlive the text.
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);
};
} // namespace morphglass::detail
