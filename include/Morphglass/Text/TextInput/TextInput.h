//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Scene/Layer.h"
#include <cstddef>
#include <optional>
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

// What the keys of a keyboard on the screen are for.
enum class KeyboardType {
    Default,
    ASCII,
    NumbersAndPunctuation,
    URL,
    NumberPad,
    PhonePad,
    EmailAddress,
    DecimalPad,
    WebSearch
};

// What its Return key says.
enum class ReturnKeyType { Default, Go, Join, Next, Route, Search, Send, Done, Continue };

enum class AutocapitalizationType { None, Words, Sentences, AllCharacters };

// What a text is, from which the system offers what it knows: a saved password, the code of a message, or a
// person's address.
enum class TextContentType {
    Unspecified,
    Name,
    NamePrefix,
    GivenName,
    MiddleName,
    FamilyName,
    NameSuffix,
    Nickname,
    JobTitle,
    OrganizationName,
    FullStreetAddress,
    StreetAddressLine1,
    StreetAddressLine2,
    AddressCity,
    AddressState,
    CountryName,
    PostalCode,
    TelephoneNumber,
    EmailAddress,
    URL,
    CreditCardNumber,
    Username,
    Password,
    NewPassword,
    OneTimeCode
};

// How a text wants to be typed. iOS and Android follow all of it, and browsers the keys and the content. A
// computer has no use for it.
struct TextInputTraits {
    KeyboardType keyboardType = KeyboardType::Default;
    ReturnKeyType returnKeyType = ReturnKeyType::Default;
    AutocapitalizationType autocapitalization = AutocapitalizationType::Sentences;
    bool autocorrects = true;
    TextContentType textContentType = TextContentType::Unspecified;

    bool operator==(const TextInputTraits &) const = default;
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

    virtual TextInputTraits textInputTraits() const {
        return {};
    }

    // MARK: The text around the caret
    //
    // From it a system capitalizes, corrects, predicts, and moves the caret. Without it, typing still works.

    virtual size_t textLength() const {
        return 0;
    }

    // Offsets past the end stop at it. A secret gives something else of the same length.
    virtual std::string textInRange(TextRange) const {
        return {};
    }

    virtual TextRange selectedTextRange() const {
        return {};
    }

    virtual void setSelectedTextRange(TextRange) {}

    virtual std::optional<TextRange> markedTextRange() const {
        return {};
    }

    // Where the first line of a range is, in the window's coordinates.
    virtual lightmorph::Rect firstRectForRange(TextRange) const {
        return caretRect();
    }

    // The offset nearest a point of the window.
    virtual size_t closestOffsetToPoint(lightmorph::Point) {
        return 0;
    }
};
} // namespace morphglass
