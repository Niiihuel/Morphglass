//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <optional>

namespace morphglass {
enum class SymbolEffectDirection { Up, Down };

// An animation of a symbol image, for ImageView.
struct SymbolEffect {
    enum class Kind { Appear, Disappear, Scale, Bounce, Pulse, VariableColor, Wiggle, Breathe, Rotate };

    enum class Wiggle { Clockwise, CounterClockwise, Left, Right, Up, Down };

    // Comes into view growing, or shrinking down to its size.
    static SymbolEffect appear(SymbolEffectDirection direction = SymbolEffectDirection::Up);

    // Leaves growing or shrinking. It stays hidden until it appears or the effect is removed.
    static SymbolEffect disappear(SymbolEffectDirection direction = SymbolEffectDirection::Down);

    // Stays larger or smaller until the effect is removed.
    static SymbolEffect scale(SymbolEffectDirection direction = SymbolEffectDirection::Up);

    static SymbolEffect bounce(SymbolEffectDirection direction = SymbolEffectDirection::Up);

    // Fades out and in.
    static SymbolEffect pulse();

    // Lights the parts of the symbol one after the other. Cumulative parts stay lit until the last one is,
    // and otherwise one is lit at a time; reversing goes back the way it came. The parts that are not lit are
    // dimmed or hidden.
    static SymbolEffect
    variableColor(bool cumulative = true, bool reversing = false, bool hidesInactiveParts = false);

    static SymbolEffect wiggle(Wiggle direction = Wiggle::Clockwise);

    // Grows and shrinks, and fades with it when it pulses.
    static SymbolEffect breathe(bool pulses = true);

    static SymbolEffect rotate(bool clockwise = true);

    Kind kind = Kind::Bounce;
    SymbolEffectDirection direction = SymbolEffectDirection::Up;
    Wiggle wiggleDirection = Wiggle::Clockwise;
    bool cumulative = false;
    bool reversing = false;
    bool hidesInactiveParts = false;
    bool pulses = false;
    bool clockwise = true;

    bool operator==(const SymbolEffect &) const = default;
};

struct SymbolEffectOptions {
    double speed = 1;
    // How many times it plays; zero goes on until the effect is removed. Without a number a bounce and a
    // wiggle play once, and the others go on.
    std::optional<unsigned> repeatCount;
    // The rest between one time and the next, in seconds.
    double repeatDelay = 0;

    bool operator==(const SymbolEffectOptions &) const = default;
};

// How a symbol image gives way to another: which way the old one leaves and the new one comes. OffUp drops
// the old one at once.
enum class SymbolReplaceTransition { DownUp, UpUp, OffUp };
} // namespace morphglass
