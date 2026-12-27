//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <string>
#include <string_view>

namespace morphglass::detail {
// The words for a symbol: those of what it usually does, or else the ones in its name.
std::string symbolAccessibilityLabel(std::string_view name);
} // namespace morphglass::detail
