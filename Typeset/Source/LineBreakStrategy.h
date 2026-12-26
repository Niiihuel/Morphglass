//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <cstddef>
#include <optional>
#include <string_view>

namespace typeset::detail {
// Where the second line of a paragraph of two starts for its last word not to be alone: a word earlier. The
// text is the paragraph's, whose second line starts at `second`. Measured in iOS 27, where longer paragraphs
// keep their last word alone.
inline std::optional<size_t> pushedOutLine(std::u16string_view text, size_t second) {
    constexpr std::u16string_view spaces = u" \t";
    const auto last = text.substr(second);
    const size_t word = last.find_first_not_of(spaces);
    const size_t wordEnd = last.find_first_of(spaces, word);
    if (word == last.npos || last.find_first_not_of(spaces, wordEnd) != last.npos) {
        return std::nullopt;
    }
    const auto first = text.substr(0, second);
    const size_t end = first.find_last_not_of(spaces);
    // A word that goes on in the second line has no space after it.
    const size_t space =
        end == first.npos || end + 1 == first.size() ? first.npos : first.find_last_of(spaces, end);
    if (space == first.npos || first.find_first_not_of(spaces) > space) {
        return std::nullopt;
    }
    return space + 1;
}
} // namespace typeset::detail
