//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Text/TextEditing/TextSearch.h"
#include <algorithm>
#include <string>

namespace morphglass::detail {
namespace {
char16_t lowercased(char16_t unit) {
    const auto shifted = [&](char16_t first, char16_t last, int distance) {
        return unit >= first && unit <= last ? static_cast<char16_t>(unit + distance) : unit;
    };
    if (unit < 0x80) {
        return shifted('A', 'Z', 0x20);
    }
    if (unit < 0x100) {
        return unit == 0xD7 ? unit : shifted(0xC0, 0xDE, 0x20);
    }
    if (unit < 0x180) {
        // Pairs of a capital and its letter. The Turkish i has other rules.
        if (unit == 0x178) {
            return 0xFF;
        }
        const bool evenCapitals =
            (unit < 0x138 && unit != 0x130 && unit != 0x131) || (unit > 0x149 && unit < 0x178);
        const bool oddCapitals = (unit > 0x138 && unit < 0x149) || (unit > 0x178 && unit < 0x17F);
        return static_cast<char16_t>(
            unit + ((evenCapitals && unit % 2 == 0) || (oddCapitals && unit % 2 == 1) ? 1 : 0)
        );
    }
    if (unit >= 0x386 && unit < 0x3AC) {
        switch (unit) {
            case 0x386:
                return 0x3AC;
            case 0x38C:
                return 0x3CC;
            case 0x38E:
            case 0x38F:
                return static_cast<char16_t>(unit + 63);
            default:
                return unit < 0x38B ? shifted(0x388, 0x38A, 37) : shifted(0x391, 0x3AB, 0x20);
        }
    }
    if (unit >= 0x400 && unit < 0x430) {
        return static_cast<char16_t>(unit + (unit < 0x410 ? 0x50 : 0x20));
    }
    return unit;
}
} // namespace

std::vector<TextRange>
rangesOfText(std::u16string_view text, std::u16string_view query, bool matchesCase, bool wholeWords) {
    std::vector<TextRange> ranges;
    if (query.empty()) {
        return ranges;
    }
    std::u16string foldedText;
    std::u16string foldedQuery;
    if (!matchesCase) {
        // Every letter keeps its length, so the offsets are those of the text.
        foldedText.resize(text.size());
        std::ranges::transform(text, foldedText.begin(), lowercased);
        foldedQuery.resize(query.size());
        std::ranges::transform(query, foldedQuery.begin(), lowercased);
        text = foldedText;
        query = foldedQuery;
    }
    const auto splitsWord = [&](size_t offset) {
        return offset > 0 && offset < text.size() && isWordUnit(text[offset - 1]) && isWordUnit(text[offset]);
    };
    for (size_t offset = text.find(query); offset != std::u16string_view::npos;) {
        const TextRange range{offset, query.size()};
        const bool found = !wholeWords || (!splitsWord(range.location) && !splitsWord(range.end()));
        if (found) {
            ranges.push_back(range);
        }
        offset = text.find(query, found ? range.end() : offset + 1);
    }
    return ranges;
}
} // namespace morphglass::detail
