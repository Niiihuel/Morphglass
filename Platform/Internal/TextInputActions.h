//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Application/Window.h"
#include "Morphglass/Application/WindowScene.h"
#include "Morphglass/Text/TextInput/TextInput.h"
#include <memory>
#include <string_view>

// What a system asks of the text that has the focus.
namespace morphglass::detail {
// Another text in the place of a range. The caret goes after it, or stays with the text that it was in when
// that comes later.
inline void replaceText(TextInput &input, TextRange range, std::string_view text) {
    const auto caret = input.selectedTextRange();
    const size_t length = input.textLength();
    input.setSelectedTextRange(range);
    input.insertText(text);
    if (caret.location > range.end()) {
        input.setSelectedTextRange({caret.location + input.textLength() - length, caret.length});
    }
}

// The standard editing actions, of what has the focus: "cut", "copy", "paste", "selectAll", "undo", "redo".
inline std::shared_ptr<Responder> responderFor(const WindowScene &scene, std::string_view action) {
    const auto window = scene.keyWindow();
    const auto responder = window ? window->firstResponder() : nullptr;
    return responder && responder->canPerformAction(action, nullptr) ? responder : nullptr;
}

inline bool performEditingAction(const WindowScene &scene, std::string_view action) {
    const auto responder = responderFor(scene, action);
    if (responder) {
        responder->performAction(action, nullptr, nullptr);
    }
    return responder != nullptr;
}
} // namespace morphglass::detail
