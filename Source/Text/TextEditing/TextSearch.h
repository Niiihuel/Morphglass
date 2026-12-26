//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Text/TextInput/TextInput.h"
#include <string_view>
#include <vector>

namespace morphglass::detail {
// Letters, digits and the underscore, and everything beyond Latin punctuation.
bool isWordUnit(char16_t unit);

// The places where the text has the query, in order and without overlaps. Without matchesCase the case of
// Latin, Greek and Cyrillic letters is ignored.
std::vector<TextRange>
rangesOfText(std::u16string_view text, std::u16string_view query, bool matchesCase, bool wholeWords);
} // namespace morphglass::detail
