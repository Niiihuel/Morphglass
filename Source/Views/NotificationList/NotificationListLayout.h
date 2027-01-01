//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/NotificationList/NotificationList.h"

namespace morphglass::detail::notification {
// Measured on macOS 27.
constexpr double cardGap = 6;
// How far each card of a group comes out below the one over it, and how much of its width shows.
constexpr double stackStep = 8;
constexpr double stackScales[] = {1, 0.932, 0.88};
// Over the heading of a group that is spread and of those seen before, and under each.
constexpr double groupHeadingGap = 23;
constexpr double seenHeadingGap = 16;
constexpr double firstHeadingGap = 1;
constexpr double groupHeadingEnd = 7;
constexpr double seenHeadingEnd = 8;
// Under a group that is spread.
constexpr double groupEnd = 22;
constexpr double clearGap = 16;
constexpr double clearHeight = 20;

struct CardPlace {
    lightmorph::Rect frame;
    double scale = 1;
    // To the right, for a banner that is not there.
    double offset = 0;
    double blur = 0;
    // Those of a group under its third are not seen.
    bool isShown = true;
    // How many are under it, for the one over a group.
    size_t under = 0;
    // Under another.
    bool isCovered = false;
};

struct HeadingPlace {
    double y = 0;
    std::string title;
    // Of those seen before, or of a group, which may be in both parts.
    bool isSeen = false;
    std::optional<std::string> group;

    bool isSame(const HeadingPlace &other) const {
        return isSeen == other.isSeen && group == other.group;
    }
};

using Seen = std::optional<NotificationItem::Date>;

inline bool isSeen(const NotificationItem &item, const Seen &seen) {
    return seen && item.date <= *seen;
}

struct ListPlaces {
    std::vector<CardPlace> cards;
    std::vector<HeadingPlace> headings;
    // Where the cards end.
    double bottom = 0;
};

// The last ones first, and those of a group together, where its last one is. Those seen before go apart.
std::vector<NotificationItem> inOrder(std::vector<NotificationItem> items, const Seen &seen = {});

// For items in order, with the height of each.
ListPlaces placeCards(
    const std::vector<NotificationItem> &items,
    const std::vector<double> &heights,
    const std::string &expanded,
    const Seen &seen = {}
);

// How long ago it was, in few letters, and nothing for less than a minute.
std::string timeSince(NotificationItem::Date date, NotificationItem::Date now);
} // namespace morphglass::detail::notification
