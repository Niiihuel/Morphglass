//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#import <Foundation/Foundation.h>
#include "Platform/Internal/TextInputActions.h"
#include "Morphglass/Text/TextInput/TextInput.h"
#include <algorithm>
#include <memory>
#include <string>
#include <string_view>

// What the UIKit and the AppKit host share to take text.
namespace morphglass::detail {
inline NSRange rangeFrom(TextRange range) {
    return NSMakeRange(range.location, range.length);
}

inline TextRange rangeFrom(NSRange range) {
    return {range.location, range.length};
}

// Of a string, or of an attributed one.
inline std::string utf8From(id text) {
    NSString *plain = [text isKindOfClass:NSAttributedString.class] ? [text string] : text;
    return plain.UTF8String ?: "";
}

// What the system knows of a text. The host tells it when the text changes in another way.
struct TextInputState {
    TextRange selection;
    size_t length = 0;
    // What the caret comes after: enough for a keyboard, and the same work for a long text.
    std::string before;

    TextInputState() = default;

    explicit TextInputState(const TextInput &input)
        : selection(input.selectedTextRange()), length(input.textLength()) {
        const size_t start = selection.location - std::min<size_t>(selection.location, 64);
        before = input.textInRange({start, selection.location - start});
    }

    bool operator==(const TextInputState &) const = default;
};
} // namespace morphglass::detail
