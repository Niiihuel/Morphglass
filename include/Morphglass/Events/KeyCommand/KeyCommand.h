//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Events/InputEvents.h"
#include <functional>
#include <string>

namespace morphglass {
// What a keyboard shortcut does. A responder offers its own from keyCommands(), and a control may have one.
struct KeyCommand {
    // The modifier of the platform's shortcuts: Command on Apple's, Control on the others. In a browser
    // either one.
    static constexpr uint32_t Primary = 1u << 31;

    // The character the key types, such as "f". Empty for a key that has a name.
    std::string input;
    Key key = Key::Unknown;
    // InputModifier bits and Primary. The event has to have exactly these.
    uint32_t modifiers = Primary;
    std::string title;
    std::function<void()> handler;
    bool isEnabled = true;
    // Whether it goes before what the first responder does with the key.
    bool wantsPriorityOverSystemBehavior = false;

    bool matches(const KeyEvent &event) const;

    // Whether the key alone types or moves in text, which goes before the command while text is being edited.
    bool isPlain() const {
        return !(modifiers & (Primary | Command | ControlModifier | Option)) && key != Key::Escape;
    }

    // As menus show it: "\u2318F" on Apple's platforms and "Ctrl+F" on the others.
    std::string displayText() const;
};
} // namespace morphglass
