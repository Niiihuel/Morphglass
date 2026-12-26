//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Images/SymbolEffect.h"

namespace morphglass {
SymbolEffect SymbolEffect::appear(SymbolEffectDirection direction) {
    return {.kind = Kind::Appear, .direction = direction};
}

SymbolEffect SymbolEffect::disappear(SymbolEffectDirection direction) {
    return {.kind = Kind::Disappear, .direction = direction};
}

SymbolEffect SymbolEffect::scale(SymbolEffectDirection direction) {
    return {.kind = Kind::Scale, .direction = direction};
}

SymbolEffect SymbolEffect::bounce(SymbolEffectDirection direction) {
    return {.kind = Kind::Bounce, .direction = direction};
}

SymbolEffect SymbolEffect::pulse() {
    return {.kind = Kind::Pulse};
}

SymbolEffect SymbolEffect::variableColor(bool cumulative, bool reversing, bool hidesInactiveParts) {
    return {
        .kind = Kind::VariableColor,
        .cumulative = cumulative,
        .reversing = reversing,
        .hidesInactiveParts = hidesInactiveParts
    };
}

SymbolEffect SymbolEffect::wiggle(Wiggle direction) {
    return {.kind = Kind::Wiggle, .wiggleDirection = direction};
}

SymbolEffect SymbolEffect::breathe(bool pulses) {
    return {.kind = Kind::Breathe, .pulses = pulses};
}

SymbolEffect SymbolEffect::rotate(bool clockwise) {
    return {.kind = Kind::Rotate, .clockwise = clockwise};
}
} // namespace morphglass
