//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Events/FocusSystem/Internal/ReadingOrder.h"
#include <algorithm>
#include <iterator>

namespace morphglass::detail {
std::vector<std::shared_ptr<View>> inReadingOrder(const View &parent, bool (*includes)(const View &)) {
    struct Placed {
        std::shared_ptr<View> view;
        double top;
        double bottom;
        double leading;
        size_t row = 0;
    };

    const bool rtl =
        parent.effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    std::vector<Placed> placed;
    for (const auto &view : parent.subviews()) {
        if (includes(*view)) {
            // Without what bars and sidebars cover of a page that goes under them.
            const auto size = view->bounds().size;
            const auto safe = view->safeAreaInsets();
            const auto center = view->center();
            const double left = center.x - size.width / 2 + safe.left;
            const double right = center.x + size.width / 2 - safe.right;
            placed.push_back(
                {view,
                 center.y - size.height / 2 + safe.top,
                 center.y + size.height / 2 - safe.bottom,
                 rtl ? -right : left}
            );
        }
    }
    // A bar before the page that begins with it.
    std::ranges::stable_sort(placed, [](const Placed &a, const Placed &b) {
        return a.top != b.top ? a.top < b.top : a.bottom < b.bottom;
    });
    size_t first = 0;
    for (size_t index = 1; index < placed.size(); ++index) {
        const auto &start = placed[first];
        auto &current = placed[index];
        const double beside = std::min(start.bottom, current.bottom) - current.top;
        const double lower = std::min(start.bottom - start.top, current.bottom - current.top);
        const bool below = beside <= 0 || beside < lower / 2;
        current.row = start.row + (below ? 1 : 0);
        if (below) {
            first = index;
        }
    }
    std::ranges::stable_sort(placed, [](const Placed &a, const Placed &b) {
        return a.row != b.row ? a.row < b.row : a.leading < b.leading;
    });
    std::vector<std::shared_ptr<View>> result;
    std::ranges::transform(placed, std::back_inserter(result), &Placed::view);
    return result;
}
} // namespace morphglass::detail
