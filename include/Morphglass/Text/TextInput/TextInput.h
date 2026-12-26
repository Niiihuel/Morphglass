//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Scene/Layer.h"
#include <cstddef>
#include <string>
#include <string_view>

namespace morphglass {
// A run of text in UTF-16 offsets, as Typeset's layouts use.
struct TextRange {
    size_t location = 0;
    size_t length = 0;

    size_t end() const {
        return location + length;
    }

    bool operator==(const TextRange &) const = default;
};

// A responder that takes typed text. While the key window's first responder is one
// (WindowScene::textInput), the platform host turns on the system's text input, tells it where the caret
// is, and sends it what the user types or composes. Keys that type no text, and shortcuts, keep arriving
// as key events. Text is UTF-8.
class TextInput {
    public:
    virtual ~TextInput() = default;

    // Text the user typed, pasted or finished composing. It replaces the composition, or else the selection.
    virtual void insertText(std::string_view text) = 0;

    // The unfinished text of an input method, replacing the previous one or the selection. `selection` is
    // the part the input method is working on, or its caret, within `text`.
    virtual void setMarkedText(std::string_view text, TextRange selection) = 0;

    // Keeps the composition's text as it is and ends it.
    virtual void unmarkText() = 0;

    virtual bool hasMarkedText() const = 0;

    // The selected text a host may copy; empty when nothing is selected or the text is secret.
    virtual std::string selectedText() const = 0;

    // Whether the text is secret: the host asks for an input without suggestions or history.
    virtual bool isSecureTextEntry() const = 0;

    // A read-only text view can take focus for selection without opening the keyboard.
    virtual bool isEditable() const {
        return true;
    }

    // Where the caret is, in the window's coordinates: input methods show their candidates beside it.
    virtual lightmorph::Rect caretRect() const = 0;
};
} // namespace morphglass
