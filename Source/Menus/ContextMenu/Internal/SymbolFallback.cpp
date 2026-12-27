//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Menus/ContextMenu/Internal/SymbolFallback.h"
#include <array>
#include <utility>

namespace morphglass::detail::contextMenu {
std::string_view symbolFallbackText(std::string_view name) {
    static constexpr std::array<std::pair<std::string_view, std::string_view>, 6> texts{{
        {"checkmark", "✓"},
        {"minus", "−"},
        {"chevron.forward", "›"},
        {"chevron.backward", "‹"},
        {"chevron.down", "⌄"},
        {"chevron.up", "⌃"},
    }};
    for (const auto &[symbol, text] : texts) {
        if (symbol == name) {
            return text;
        }
    }
    return {};
}
} // namespace morphglass::detail::contextMenu
