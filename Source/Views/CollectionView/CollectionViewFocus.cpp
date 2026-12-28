//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Application/Window.h"
#include "Morphglass/Views/CollectionView/CollectionView.h"
#include "Morphglass/Views/CollectionView/CollectionViewCell.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace morphglass {
lightmorph::Rect CollectionView::shownFrame(const CollectionViewLayoutAttributes &attributes) const {
    auto frame = attributes.frame();
    if (const auto offset = layout_->orthogonalScrollOffsetForSection(attributes.indexPath().section)) {
        frame.origin.x -= offset->x;
        frame.origin.y -= offset->y;
    }
    return frame;
}

bool CollectionView::canFocusItem(const IndexPath &indexPath) {
    const auto observer = delegate();
    return allowsEffectiveSelectionOrPrimaryAction(indexPath) &&
           (!observer || observer->shouldHighlightItemAtIndexPath(*this, indexPath));
}

std::shared_ptr<CollectionViewCell> CollectionView::preferredFocusedCell() {
    auto visible = indexPathsForVisibleItems();
    std::erase_if(visible, [this](const auto &indexPath) { return !canFocusItem(indexPath); });
    if (visible.empty()) {
        return nullptr;
    }
    std::ranges::sort(visible);
    auto chosen = std::ranges::find_if(visible, [this](const auto &indexPath) {
        return indexPath == focusedIndexPath_;
    });
    if (chosen == visible.end()) {
        chosen = std::ranges::find_if(visible, [this](const auto &indexPath) {
            return selectedIndexPaths_.contains(indexPath);
        });
    }
    return cellForItemAtIndexPath(chosen == visible.end() ? visible.front() : *chosen);
}

bool CollectionView::focusItemAtIndexPath(const IndexPath &indexPath) {
    const auto attributes = layoutAttributesForItemAtIndexPath(indexPath);
    const auto owner = window();
    if (!attributes || !owner || !canFocusItem(indexPath)) {
        return false;
    }
    scrollRectToVisible(shownFrame(*attributes), false);
    layoutIfNeeded();
    const auto cell = cellForItemAtIndexPath(indexPath);
    if (!cell || !owner->focusSystem().focus(cell)) {
        return false;
    }
    focusedIndexPath_ = indexPath;
    return true;
}

bool CollectionView::handleKeyEvent(const KeyEvent &event) {
    constexpr uint32_t modifiers = Shift | ControlModifier | Option | Command;
    const auto owner = window();
    const auto cell =
        owner ? std::dynamic_pointer_cast<CollectionViewCell>(owner->focusSystem().focusedView()) : nullptr;
    const auto current =
        cell && event.pressed && (event.modifiers & modifiers) == 0 ? indexPathForCell(cell) : std::nullopt;
    if (!current) {
        return ScrollView::handleKeyEvent(event);
    }
    focusedIndexPath_ = current;
    if (event.key == Key::Space || event.key == Key::Return) {
        if (!event.repeats) {
            const auto lifetime = shared_from_this();
            userSelectItem(*current);
        }
        return true;
    }
    const bool horizontal = event.key == Key::Left || event.key == Key::Right;
    const bool vertical = event.key == Key::Up || event.key == Key::Down;
    const auto attributes = layoutAttributesForItemAtIndexPath(*current);
    if (!attributes || (!horizontal && !vertical)) {
        return ScrollView::handleKeyEvent(event);
    }
    const double sign = event.key == Key::Right || event.key == Key::Down ? 1 : -1;
    const auto from = shownFrame(*attributes);
    const auto viewport = bounds();
    const auto content = contentSize();
    // First what a scroll of one screen would show, then all there is.
    for (const bool all : {false, true}) {
        lightmorph::Rect area{
            0, 0, std::max(content.width, viewport.size.width), std::max(content.height, viewport.size.height)
        };
        if (!all) {
            area = {
                viewport.origin.x - (horizontal ? viewport.size.width : 0),
                viewport.origin.y - (vertical ? viewport.size.height : 0),
                viewport.size.width * (horizontal ? 3 : 1),
                viewport.size.height * (vertical ? 3 : 1)
            };
        }
        std::optional<IndexPath> best;
        double bestDistance = std::numeric_limits<double>::infinity();
        for (const auto &candidate : collectionViewLayout()->layoutAttributesForElementsInRect(area)) {
            if (candidate->representedElementCategory() != CollectionElementCategory::Cell ||
                candidate->isHidden() || candidate->indexPath() == *current) {
                continue;
            }
            const auto frame = shownFrame(*candidate);
            const double dx = frame.origin.x + frame.size.width / 2 - from.origin.x - from.size.width / 2;
            const double dy = frame.origin.y + frame.size.height / 2 - from.origin.y - from.size.height / 2;
            const double along = sign * (horizontal ? dx : dy);
            // Those ahead, by lines: the nearest line, and in it the nearest item.
            if (along <= 1 || (horizontal && std::abs(dy) > (frame.size.height + from.size.height) / 2 - 1)) {
                continue;
            }
            const double distance = along * 1000 + std::abs(horizontal ? dy : dx);
            if (distance < bestDistance && canFocusItem(candidate->indexPath())) {
                bestDistance = distance;
                best = candidate->indexPath();
            }
        }
        if (best) {
            return focusItemAtIndexPath(*best);
        }
    }
    // At the end of the list the key does nothing, instead of leaving it, which a remote has no other way to.
    return traitCollection().userInterfaceIdiom != UserInterfaceIdiom::TV;
}
} // namespace morphglass
