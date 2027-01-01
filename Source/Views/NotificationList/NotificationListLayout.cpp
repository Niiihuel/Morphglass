//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Source/Views/NotificationList/NotificationListLayout.h"
#include "Morphglass/Text/Localization/Localization.h"
#include <algorithm>
#include <iterator>

namespace morphglass::detail::notification {
std::vector<NotificationItem> inOrder(std::vector<NotificationItem> items, const Seen &seen) {
    std::ranges::stable_sort(items, std::greater{}, &NotificationItem::date);
    for (auto first = items.begin(); first != items.end();) {
        const auto next = std::next(first);
        first = first->group.empty() ? next : std::stable_partition(next, items.end(), [&](const auto &item) {
            return item.group == first->group && isSeen(item, seen) == isSeen(*first, seen);
        });
    }
    return items;
}

ListPlaces placeCards(
    const std::vector<NotificationItem> &items,
    const std::vector<double> &heights,
    const std::string &expanded,
    const Seen &seen
) {
    ListPlaces result;
    double y = 0;
    // Between what is over and what comes.
    double gap = 0;
    const auto addHeading = [&](HeadingPlace heading, double over, double under) {
        heading.y = y + (y > 0 ? std::max(gap, over) : firstHeadingGap);
        y = heading.y + clearHeight;
        gap = under;
        result.headings.push_back(std::move(heading));
    };
    for (size_t first = 0; first < items.size();) {
        const auto &group = items[first].group;
        size_t end = first + 1;
        const bool wasSeen = isSeen(items[first], seen);
        if (wasSeen && first > 0 && !isSeen(items[first - 1], seen)) {
            addHeading(
                {.title = Localization::text("Notification Center"), .isSeen = true},
                seenHeadingGap,
                seenHeadingEnd
            );
        }
        while (!group.empty() && end < items.size() && items[end].group == group &&
               isSeen(items[end], seen) == wasSeen) {
            ++end;
        }
        const size_t count = end - first;
        if (count > 1 && group != expanded) {
            constexpr size_t shown = std::size(stackScales);
            y += gap;
            for (size_t index = 0; index < count; ++index) {
                const size_t step = std::min(index, shown - 1);
                result.cards.push_back(
                    {.frame = {0, y + double(step) * stackStep, NotificationList::width, heights[first]},
                     .scale = stackScales[step],
                     .isShown = index < shown,
                     .under = index ? 0 : count - 1,
                     .isCovered = index > 0}
                );
            }
            y += heights[first] + double(std::min(count, shown) - 1) * stackStep;
            gap = cardGap;
        } else {
            if (count > 1) {
                addHeading(
                    {.title = items[first].groupTitle, .isSeen = wasSeen, .group = group},
                    groupHeadingGap,
                    groupHeadingEnd
                );
            }
            for (size_t index = first; index < end; ++index) {
                y += gap;
                result.cards.push_back({.frame = {0, y, NotificationList::width, heights[index]}});
                y += heights[index];
                gap = cardGap;
            }
            gap = count > 1 ? groupEnd : cardGap;
        }
        first = end;
    }
    result.bottom = y;
    return result;
}

std::string timeSince(NotificationItem::Date date, NotificationItem::Date now) {
    const auto minutes = std::chrono::duration_cast<std::chrono::minutes>(now - date).count();
    if (minutes < 1) {
        return {};
    }
    if (minutes < 60) {
        return Localization::text("%1m ago", {std::to_string(minutes)});
    }
    if (minutes < 24 * 60) {
        return Localization::text("%1h ago", {std::to_string(minutes / 60)});
    }
    return Localization::text("%1d ago", {std::to_string(minutes / (24 * 60))});
}
} // namespace morphglass::detail::notification
