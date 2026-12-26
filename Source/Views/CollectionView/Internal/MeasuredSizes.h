//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/CollectionView/CollectionViewLayout.h"
#include <algorithm>
#include <functional>
#include <optional>
#include <utility>
#include <vector>

namespace morphglass::detail::collectionView {
// What a layout measured follows its items as others are deleted, inserted or moved. Reloaded items and moved
// sections are measured again. The keys are index paths, or have one.
template <typename Map, typename IndexPathOf, typename WithIndexPath>
void shiftMeasuredSizes(
    Map &sizes,
    const std::vector<CollectionViewUpdateItem> &updateItems,
    const IndexPathOf &indexPathOf,
    const WithIndexPath &withIndexPath
) {
    std::vector<IndexPath> removedItems;
    std::vector<IndexPath> insertedItems;
    std::vector<size_t> removedSections;
    std::vector<size_t> insertedSections;
    std::vector<std::pair<IndexPath, typename Map::value_type>> moved;
    for (const auto &item : updateItems) {
        const auto action = item.updateAction();
        const auto before = item.indexPathBeforeUpdate();
        const auto after = item.indexPathAfterUpdate();
        const bool section = item.isSectionOperation();
        if (action == CollectionUpdateAction::Reload) {
            for (const auto &path : {before, after}) {
                std::erase_if(sizes, [&](const auto &entry) {
                    const auto &key = indexPathOf(entry.first);
                    return path && (section ? key.section == path->section : key == *path);
                });
            }
            continue;
        }
        const bool moves = action == CollectionUpdateAction::Move;
        if ((moves || action == CollectionUpdateAction::Delete) && before) {
            if (section) {
                removedSections.push_back(before->section);
            } else {
                removedItems.push_back(*before);
            }
        }
        if ((moves || action == CollectionUpdateAction::Insert) && after) {
            if (section) {
                insertedSections.push_back(after->section);
            } else {
                insertedItems.push_back(*after);
            }
        }
        if (moves && !section && before && after) {
            for (const auto &entry : sizes) {
                if (indexPathOf(entry.first) == *before) {
                    moved.emplace_back(*after, entry);
                }
            }
        }
    }
    // The first ones are counted before the update and the last ones after it.
    std::ranges::sort(removedItems, std::greater{});
    std::ranges::sort(removedSections, std::greater{});
    std::ranges::sort(insertedSections);
    std::ranges::sort(insertedItems);
    const auto destination = [&](IndexPath path) -> std::optional<IndexPath> {
        const bool counted = path.item != IndexPath::NotFound;
        for (const auto &removed : removedItems) {
            if (counted && path.section == removed.section && path.item >= removed.item) {
                if (path.item == removed.item) {
                    return std::nullopt;
                }
                --path.item;
            }
        }
        for (const size_t removed : removedSections) {
            if (path.section == removed) {
                return std::nullopt;
            }
            path.section -= path.section > removed ? 1 : 0;
        }
        for (const size_t inserted : insertedSections) {
            path.section += path.section >= inserted ? 1 : 0;
        }
        for (const auto &inserted : insertedItems) {
            path.item += counted && path.section == inserted.section && path.item >= inserted.item ? 1 : 0;
        }
        return path;
    };
    Map shifted;
    for (const auto &[key, size] : sizes) {
        if (const auto path = destination(indexPathOf(key))) {
            shifted.emplace(withIndexPath(key, *path), size);
        }
    }
    for (const auto &[path, entry] : moved) {
        shifted.emplace(withIndexPath(entry.first, path), entry.second);
    }
    sizes = std::move(shifted);
}
} // namespace morphglass::detail::collectionView
