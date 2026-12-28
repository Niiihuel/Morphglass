//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Path/Path.h"
#include <string_view>

namespace morphglass::detail::handwriting {
// Text in the kit's own cursive, one line of a pen for each word: dots, accents and crossbars come after the
// word. A small letter is one unit tall, and stands on y = 0; y grows downwards. Capitals are written as
// small letters, and what has no letter here leaves a gap.
lightmorph::Path letters(std::string_view text);

// Whether every character has a letter.
bool canWrite(std::string_view text);
} // namespace morphglass::detail::handwriting
