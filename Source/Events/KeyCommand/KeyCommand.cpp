//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Events/KeyCommand/KeyCommand.h"
#include "Morphglass/Text/Localization/Localization.h"
#include <algorithm>
#include <string_view>

namespace morphglass {
namespace {
#if defined(__APPLE__)
constexpr bool usesSymbols = true;
constexpr uint32_t primary = Command;
#else
constexpr bool usesSymbols = false;
constexpr uint32_t primary = ControlModifier;
#endif
constexpr uint32_t meaningful = Shift | ControlModifier | Option | Command;

std::string folded(std::string text, bool upper) {
    std::ranges::transform(text, text.begin(), [&](char letter) {
        const char first = upper ? 'a' : 'A';
        return letter >= first && letter <= first + 25 ? static_cast<char>(letter ^ 0x20) : letter;
    });
    return text;
}

std::string nameOf(Key key) {
    switch (key) {
        case Key::Escape:
            return usesSymbols ? "\u238B" : "Esc";
        case Key::Return:
            return usesSymbols ? "\u21A9" : "Enter";
        case Key::Space:
            return usesSymbols ? "\u2423" : Localization::text("Space");
        case Key::Tab:
            return usesSymbols ? "\u21E5" : "Tab";
        case Key::Left:
            return "\u2190";
        case Key::Right:
            return "\u2192";
        case Key::Up:
            return "\u2191";
        case Key::Down:
            return "\u2193";
        case Key::Delete:
            return usesSymbols ? "\u232B" : Localization::text("Backspace");
        case Key::ForwardDelete:
            return usesSymbols ? "\u2326" : Localization::text("Del");
        case Key::Home:
            return usesSymbols ? "\u2196" : Localization::text("Home");
        case Key::End:
            return usesSymbols ? "\u2198" : Localization::text("End");
        default:
            return {};
    }
}
} // namespace

bool KeyCommand::matches(const KeyEvent &event) const {
    const uint32_t held = event.modifiers & meaningful;
    const uint32_t wanted = modifiers & meaningful;
    if (modifiers & Primary) {
#if defined(__EMSCRIPTEN__)
        if (held != (wanted | ControlModifier) && held != (wanted | Command)) {
            return false;
        }
#else
        if (held != (wanted | primary)) {
            return false;
        }
#endif
    } else if (held != wanted) {
        return false;
    }
    if (input.empty()) {
        return key != Key::Unknown && key == event.key;
    }
    return folded(input, false) == folded(event.characters, false);
}

std::string KeyCommand::displayText() const {
    const uint32_t shown = (modifiers & meaningful) | (modifiers & Primary ? primary : 0);

    // Apple's order. The others put Control first too.
    static constexpr struct {
        uint32_t modifier;
        std::string_view symbol;
        std::string_view name;
    } names[] = {
        {ControlModifier, "\u2303", "Ctrl+"},
        {Option, "\u2325", "Alt+"},
        {Shift, "\u21E7", "Shift+"},
        {Command, "\u2318", "Super+"}
    };

    std::string text;
    for (const auto &entry : names) {
        if (shown & entry.modifier) {
            text += usesSymbols ? entry.symbol : entry.name;
        }
    }
    return text + (input.empty() ? nameOf(key) : folded(input, true));
}
} // namespace morphglass
