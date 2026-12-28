//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Images/Internal/SymbolAccessibilityLabel.h"
#include "Morphglass/Text/Localization/Localization.h"
#include <algorithm>
#include <array>
#include <utility>

namespace morphglass::detail {
std::string symbolAccessibilityLabel(std::string_view name) {
    static constexpr std::array<std::pair<std::string_view, std::string_view>, 40> labels{{
        {"airplay.audio", "AirPlay"},
        {"airplay.video", "AirPlay"},
        {"arrow.clockwise", "Refresh"},
        {"arrow.down.right.and.arrow.up.left", "Exit Full Screen"},
        {"arrow.up.left.and.arrow.down.right", "Full Screen"},
        {"arrow.uturn.backward", "Undo"},
        {"arrow.uturn.forward", "Redo"},
        {"backward", "Previous"},
        {"captions.bubble", "Subtitles"},
        {"chevron.backward", "Back"},
        {"chevron.down", "Down"},
        {"chevron.forward", "Forward"},
        {"chevron.up", "Up"},
        {"doc.on.clipboard", "Paste"},
        {"doc.on.doc", "Copy"},
        {"ellipsis", "More"},
        {"forward", "Next"},
        {"gauge.with.needle", "Speed"},
        {"info", "More Info"},
        {"line.3.horizontal", "Menu"},
        {"magnifyingglass", "Search"},
        {"list.bullet", "Bulleted List"},
        {"list.dash", "Dashed List"},
        {"list.number", "Numbered List"},
        {"mic", "Dictate"},
        {"minus", "Remove"},
        {"pip.enter", "Picture in Picture"},
        {"plus", "Add"},
        {"questionmark", "Help"},
        {"sidebar.left", "Sidebar"},
        {"speaker", "Volume"},
        {"speaker.slash", "Muted"},
        {"speaker.wave.1", "Volume"},
        {"speaker.wave.3", "Volume"},
        {"square.and.arrow.up", "Share"},
        {"text.aligncenter", "Center"},
        {"text.alignleft", "Align Left"},
        {"text.alignright", "Align Right"},
        {"text.justify", "Justify"},
        {"xmark", "Close"},
    }};
    // Their variants mean the same.
    for (const std::string_view variant : {".fill", ".circle", ".square"}) {
        if (name.ends_with(variant)) {
            name.remove_suffix(variant.size());
        }
    }
    const auto found = std::ranges::find(labels, name, [](const auto &entry) { return entry.first; });
    if (found != labels.end()) {
        return Localization::text(found->second);
    }
    std::string words(name);
    std::ranges::replace(words, '.', ' ');
    if (!words.empty() && words.front() >= 'a' && words.front() <= 'z') {
        words.front() += 'A' - 'a';
    }
    return words;
}
} // namespace morphglass::detail
