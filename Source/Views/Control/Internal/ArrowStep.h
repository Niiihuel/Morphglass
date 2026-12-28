//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/LiquidLens/LiquidLensView.h"

namespace morphglass::detail {
// The change that an arrow asks of a focused control: 1 towards the trailing edge or up, -1 the other way,
// and 0 for any other key.
inline int arrowStep(const Control &control, const KeyEvent &event, bool vertical) {
    constexpr uint32_t modifiers = Shift | ControlModifier | Option | Command;
    if (!event.pressed || (event.modifiers & modifiers) != 0 || !control.isEnabled() ||
        !control.isFocused()) {
        return 0;
    }
    // The arrows are the only way that a remote has to go on to what is above and below.
    vertical = vertical && control.traitCollection().userInterfaceIdiom != UserInterfaceIdiom::TV;
    const bool rtl =
        control.effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    switch (event.key) {
        case Key::Left:
            return rtl ? 1 : -1;
        case Key::Right:
            return rtl ? -1 : 1;
        case Key::Up:
            return vertical ? 1 : 0;
        case Key::Down:
            return vertical ? -1 : 0;
        default:
            return 0;
    }
}

// What an arrow does at the end of a row of choices: a remote leaves it, and a keyboard stays.
inline bool keepsArrowAtEnd(const View &view) {
    return view.traitCollection().userInterfaceIdiom != UserInterfaceIdiom::TV;
}

inline FocusEffect capsuleFocusEffect(const View &view) {
    const auto size = view.bounds().size;
    return {{0, 0, size.width, size.height}, size.height / 2};
}

// On the Mac only what the arrows move has the ring, and on a television it alone comes closer.
inline FocusEffect capsuleFocusEffect(const View &view, const std::shared_ptr<LiquidLensView> &lens) {
    const auto part = lens && !lens->isHidden() ? lens->lensPlaceView() : nullptr;
    const auto idiom = view.traitCollection().userInterfaceIdiom;
    if (!part || (idiom != UserInterfaceIdiom::Mac && idiom != UserInterfaceIdiom::TV)) {
        return capsuleFocusEffect(view);
    }
    auto effect = capsuleFocusEffect(*part);
    effect.part = part;
    return effect;
}
} // namespace morphglass::detail
