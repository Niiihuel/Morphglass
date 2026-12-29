//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace typeset::detail::android {

// Where text of common characters divides, as `AndroidPlatformGraphics.segmentText` says it, whose rules
// these are: Java's iterators take a fifth of a millisecond for each line of a label. Nothing for text with a
// character that may join its neighbors (marks, emoji, conjoining letters), or that isn't known here.
inline std::optional<std::vector<uint8_t>> plainSegments(std::u16string_view text) {
    constexpr uint8_t grapheme = 1;
    constexpr uint8_t lineBreak = 2;
    const auto within = [](char16_t code, char16_t first, char16_t last) {
        return code >= first && code <= last;
    };
    const auto isLetterOrDigit = [&](char16_t code) {
        return within(code, u'a', u'z') || within(code, u'A', u'Z') || within(code, u'0', u'9') ||
               (within(code, 0xC0, 0x24F) && code != 0xD7 && code != 0xF7);
    };
    const auto isIdeographic = [&](char16_t code) {
        return within(code, 0x3001, 0x9FFF) || within(code, 0xAC00, 0xD7A3) || within(code, 0xFF01, 0xFF9D);
    };
    const auto isPlain = [&](char16_t code) {
        return code < 0x250 || within(code, 0x391, 0x3FF) || within(code, 0x400, 0x482) ||
               within(code, 0x48A, 0x52F) || within(code, 0x5D0, 0x5EA) || within(code, 0x620, 0x64A) ||
               within(code, 0x2010, 0x2027) || within(code, 0x20A0, 0x20BF) ||
               // Up to the marks of tone, and past those of voice.
               within(code, 0x3000, 0x3029) || within(code, 0x3041, 0x3096) || within(code, 0x309B, 0x30FF) ||
               within(code, 0x4E00, 0x9FFF) || within(code, 0xAC00, 0xD7A3) || within(code, 0xFF01, 0xFF9D);
    };
    const auto isSpace = [](char16_t code) { return code == u' ' || code == u'\t' || code == 0x3000; };
    constexpr std::u16string_view closing = u")]}»’”,.!?:;…、。，．！？：；」』】〉》）ー";
    constexpr std::u16string_view opening = u"([{«‘“「『【〈《（";

    if (!std::ranges::all_of(text, isPlain)) {
        return std::nullopt;
    }
    std::vector<uint8_t> flags(text.size() + 1, grapheme);
    for (size_t index = 1; index < text.size(); ++index) {
        const char16_t before = text[index - 1];
        const char16_t after = text[index];
        if (before == u'\r' && after == u'\n') {
            flags[index] = 0;
        } else if (isSpace(after)) {
            continue;
        } else if (isSpace(before)) {
            flags[index] |= lineBreak;
        } else if (closing.find(after) != closing.npos || opening.find(before) != opening.npos) {
            continue;
        } else if (isIdeographic(before) || isIdeographic(after)) {
            flags[index] |= lineBreak;
        } else if (before == u'-' || before == u'–' || before == u'—' || before == u'/') {
            // After a dash only before a word, which others than these may begin too.
            if (isLetterOrDigit(after)) {
                flags[index] |= lineBreak;
            } else if (after >= 0x80 || after == u'_') {
                return std::nullopt;
            }
        }
    }
    return flags;
}

} // namespace typeset::detail::android
