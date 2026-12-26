//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Source/Views/CollectionView/Internal/CollectionViewData.h"
#include "Source/Views/CollectionView/Internal/CollectionViewUpdate.h"
#include "Source/Views/CollectionView/Internal/SubviewManager.h"
#include "Morphglass/Animation/VelocityIntegrator/VelocityIntegrator.h"
#include "Morphglass/Views/CollectionView/CollectionView.h"
#include <map>
#include <optional>
#include <set>
#include <vector>

namespace morphglass {

namespace detail::collectionView {

// Describes a single view transition within a batch update: the view animates to its final
// attributes during the update animation, and deleted views are recycled on completion.
struct ViewAnimation {
    std::shared_ptr<CollectionReusableView> view;
    CollectionElementCategory category = CollectionElementCategory::Cell;
    std::shared_ptr<CollectionViewLayoutAttributes> finalAttributes;
    bool deleteAfterAnimation = false;
    bool insertedByUpdate = false;
    bool updateZIndexAfterAnimation = false;
};

struct PrefetchItem {
    std::shared_ptr<CollectionViewLayoutAttributes> attributes;
    std::shared_ptr<CollectionViewCell> cell;
    bool needsReconfigure = false;
};

} // namespace detail::collectionView

// Tracks all view animations, remaining animation count, and completion callback for a batch update.
struct CollectionView::UpdateAnimationContext {
    std::vector<detail::collectionView::ViewAnimation> animations;
    size_t runningCount = 0;
    bool finished = true;
    UpdateCompletion completion;
    // Views visible before the update that no animation covers.
    std::vector<std::shared_ptr<CollectionReusableView>> previouslyVisibleViews;
    std::vector<std::shared_ptr<Unrolling>> unrollings;
};

// Rows on their way out from beneath the row above them, or back. They move together, so that they stay next
// to the rows below them however often the animation is interrupted.
struct CollectionView::Unrolling {
    std::weak_ptr<CollectionReusableView> above;
    // Shows only what is below that row.
    std::shared_ptr<View> clip;
    // In the coordinates of the collection view, as the clip.
    std::shared_ptr<View> rows;
    double top = 0;
    double height = 0;
    bool shown = false;
    size_t animationCount = 0;
    // At the end of a section with round corners: the row above and the rows are one shape, whose lower
    // corners go with its edge. The row shows what is inside of this shape.
    std::shared_ptr<View> shape;

    void lay(double width) const {
        const auto row = above.lock();
        const auto frame = shape && row ? row->layoutAttributes()->frame() : lightmorph::Rect{0, 0, width, 0};
        const double middle = frame.origin.x + frame.size.width / 2;
        clip->setBounds({frame.origin.x, top, frame.size.width, height});
        clip->setCenter({middle, top + height / 2});
        rows->setBounds({frame.origin.x, top, frame.size.width, height});
        rows->setCenter({middle, top + height / 2 - (shown ? 0 : height)});
        if (shape) {
            shape->setFrame({0, 0, frame.size.width, frame.size.height + (shown ? height : 0)});
        }
    }

    void roundLowerCorners(CollectionReusableView &row, double radius) {
        const auto round = [&](View &view) {
            view.layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
            view.layer()->setCornerRadii({0, radius, radius, 0});
        };
        shape = std::make_shared<View>();
        shape->setBackgroundColor(Color::white());
        round(*shape);
        round(*rows);
        rows->setClipsToBounds(true);
        row.setMask(shape);
        row.setJoinsRowsBelow(true);
    }

    void end() const {
        if (const auto row = above.lock(); row && shape && row->mask() == shape) {
            row->setMask(nullptr);
            row->setJoinsRowsBelow(false);
        }
    }
};

namespace detail::collectionView {

struct PrefetchingContext {
    std::vector<std::shared_ptr<CollectionViewLayoutAttributes>> items;
    lightmorph::Rect prefetchRect;
};

} // namespace detail::collectionView

// Prefetch cache and active prefetching context; scroll direction is tracked from recent bounds changes.
struct CollectionView::PrefetchState {
    std::map<IndexPath, detail::collectionView::PrefetchItem> cacheItems;
    std::optional<detail::collectionView::PrefetchingContext> mainContext;
    std::optional<lightmorph::Point> lastOrigin;
    lightmorph::Point direction;
};

// Legacy interactive movement (beginInteractiveMovementForItemAtIndexPath:). While an item moves, the
// displayed model differs from the data source by that one move: the item at `originalIndexPath` in the
// data source is displayed at `currentIndexPath`.
struct CollectionView::InteractiveMovement {
    IndexPath originalIndexPath;
    IndexPath currentIndexPath;
    lightmorph::Point targetPosition;
    std::shared_ptr<CollectionViewCell> cell;
    bool translating = true;
    // The size of a gap: room at `currentIndexPath` for an item that comes from elsewhere. The data source
    // has nothing for it, which IndexPath::NotFound stands for.
    std::optional<lightmorph::Size> gap = std::nullopt;

    // The data source index path of a displayed index path.
    IndexPath dataSourceIndexPath(const IndexPath &presentation) const {
        if (!translating || presentation.item == IndexPath::NotFound) {
            return presentation;
        }
        if (presentation == currentIndexPath) {
            return gap ? IndexPath{currentIndexPath.section, IndexPath::NotFound} : originalIndexPath;
        }
        auto result = presentation;
        if (result.section == currentIndexPath.section && result.item > currentIndexPath.item) {
            --result.item;
        }
        if (!gap && result.section == originalIndexPath.section && result.item >= originalIndexPath.item) {
            ++result.item;
        }
        return result;
    }

    // The displayed index path of a data source index path.
    IndexPath presentationIndexPath(const IndexPath &dataSource) const {
        if (gap && dataSource.item == IndexPath::NotFound) {
            return currentIndexPath;
        }
        if (!translating || dataSource.item == IndexPath::NotFound) {
            return dataSource;
        }
        if (!gap && dataSource == originalIndexPath) {
            return currentIndexPath;
        }
        auto result = dataSource;
        if (!gap && result.section == originalIndexPath.section && result.item > originalIndexPath.item) {
            --result.item;
        }
        if (result.section == currentIndexPath.section && result.item >= currentIndexPath.item) {
            ++result.item;
        }
        return result;
    }

    // The displayed item count of a section given its data source count.
    size_t presentationCount(size_t section, size_t count) const {
        if (gap) {
            return count + (section == currentIndexPath.section ? 1 : 0);
        }
        if (!translating || originalIndexPath.section == currentIndexPath.section) {
            return count;
        }
        if (section == originalIndexPath.section) {
            return count - 1;
        }
        if (section == currentIndexPath.section) {
            return count + 1;
        }
        return count;
    }
};

} // namespace morphglass
