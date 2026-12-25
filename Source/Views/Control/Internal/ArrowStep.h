//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "UiUi/Views/Control/Control.h"

namespace uiui::detail {
// The change that an arrow asks of a focused control: 1 towards the trailing edge or up, -1 the other way,
// and 0 for any other key.
inline int arrowStep(const Control &control, const KeyEvent &event, bool vertical) {
    constexpr uint32_t modifiers = Shift | ControlModifier | Option | Command;
    if (!event.pressed || (event.modifiers & modifiers) != 0 || !control.isEnabled() ||
        !control.isFocused()) {
        return 0;
    }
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

inline FocusEffect capsuleFocusEffect(const View &view) {
    const auto size = view.bounds().size;
    return {{0, 0, size.width, size.height}, size.height / 2};
}
} // namespace uiui::detail
