//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include <compare>
#include <cstddef>
#include <functional>
#include <limits>

namespace morphglass {

// The two-level position of an element in a collection view, identified by section and item.
// Index paths order by section, then by item.
struct IndexPath {
    // Sentinel value indicating a missing or unused index. A section-level update item uses it as
    // its item, and a layout-wide supplementary element uses it as its item.
    static constexpr size_t NotFound = std::numeric_limits<size_t>::max();

    size_t section = 0;
    size_t item = 0;

    static IndexPath forItem(size_t item, size_t section) {
        return {section, item};
    }

    auto operator<=>(const IndexPath &) const = default;

    // Written out: Microsoft's library takes a type of 16 bytes with a default comparison to its vectorized
    // searches, which do not support that size and do not compile with Clang.
    bool operator==(const IndexPath &other) const {
        return section == other.section && item == other.item;
    }
};

} // namespace morphglass

template <> struct std::hash<morphglass::IndexPath> {
    size_t operator()(const morphglass::IndexPath &indexPath) const noexcept {
        return std::hash<size_t>()(indexPath.section) * 1000003u ^ std::hash<size_t>()(indexPath.item);
    }
};
