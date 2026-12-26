//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <optional>

namespace morphglass {
// How a label goes from one text to the next when it changes inside an animation.
struct ContentTransition {
    enum class Kind { Identity, Opacity, NumericText };

    // At once.
    static ContentTransition identity() {
        return {};
    }

    // One fades into the other.
    static ContentTransition opacity() {
        return {Kind::Opacity, {}};
    }

    // The characters that change roll, upwards while the number grows and downwards while it shrinks, and the
    // others move to their new place. Without a direction the two texts are read as numbers to find it.
    static ContentTransition numericText(std::optional<bool> countsDown = {}) {
        return {Kind::NumericText, countsDown};
    }

    Kind kind = Kind::Identity;
    std::optional<bool> countsDown;

    bool operator==(const ContentTransition &) const = default;
};
} // namespace morphglass
