//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include <memory>
#include <optional>
#include <vector>

namespace morphglass::detail {
// The subviews that `includes` accepts, in rows from the top, and within a row from the leading edge. Two
// views share a row if half of the lower one is beside the other.
std::vector<std::shared_ptr<View>> inReadingOrder(const View &parent, bool (*includes)(const View &));
} // namespace morphglass::detail
