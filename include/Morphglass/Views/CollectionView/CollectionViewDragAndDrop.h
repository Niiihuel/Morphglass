//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Interactions/DragSession/DragSession.h"
#include "Morphglass/Interactions/TargetedPreview/TargetedPreview.h"
#include "Morphglass/Views/CollectionView/IndexPath.h"
#include <optional>
#include <variant>
#include <vector>

namespace morphglass {
class CollectionView;

// What the user drags out of a collection view, or a table.
class CollectionViewDragDelegate {
    public:
    virtual ~CollectionViewDragDelegate() = default;

    // Nothing if the item does not drag. If it is one of several that are selected, all of them are asked
    // for.
    virtual std::vector<DragItem>
    itemsForBeginningDrag(CollectionView &collectionView, const IndexPath &indexPath) = 0;

    // What is lifted of the cell: rows have the color of the list behind them by default.
    virtual std::optional<PreviewParameters>
    dragPreviewParametersForItemAtIndexPath(CollectionView &, const IndexPath &) {
        return std::nullopt;
    }

    virtual bool dragAllowsMoveOperation(CollectionView &) {
        return true;
    }

    virtual void dragSessionWillBegin(CollectionView &, DragSession &) {}

    // They were dropped, which is when to remove those that moved to another view.
    virtual void dragSessionWillEnd(CollectionView &, DragSession &, DropOperation) {}

    virtual void dragSessionDidEnd(CollectionView &, DragSession &, DropOperation) {}
};

enum class CollectionViewDropIntent {
    // The items show no place for it.
    Unspecified,
    // The items make room.
    InsertAtDestinationIndexPath,
    // The item takes it, such as a folder.
    InsertIntoDestinationIndexPath
};

struct CollectionViewDropProposal {
    DropOperation operation = DropOperation::Cancel;
    CollectionViewDropIntent intent = CollectionViewDropIntent::Unspecified;
};

// What was dropped and where. The delegate changes its data and the collection view, and says where each
// goes.
class CollectionViewDropCoordinator {
    public:
    struct Item {
        DragItem item;
        // Where it is, if it comes from this collection view.
        std::optional<IndexPath> sourceIndexPath;
    };

    const std::vector<Item> &items() const {
        return items_;
    }

    // To insert at, once the item that is dragged is not where it was, or the item that takes it. Empty if it
    // is not over the items.
    const std::optional<IndexPath> &destinationIndexPath() const {
        return destination_;
    }

    const CollectionViewDropProposal &proposal() const {
        return proposal_;
    }

    const DragSession &session() const {
        return session_;
    }

    // One of the items goes to a cell, which is not seen until it arrives. The index path is the one after
    // the changes. Those that go nowhere fade out where they were dropped.
    void dropItemToItemAtIndexPath(size_t item, const IndexPath &indexPath) {
        landings_.at(item) = Landing{indexPath, std::nullopt};
    }

    // Into a rect of a cell, where it goes out of sight.
    void dropItemIntoItemAtIndexPath(size_t item, const IndexPath &indexPath, lightmorph::Rect rect) {
        landings_.at(item) = Landing{indexPath, rect};
    }

    private:
    friend class CollectionView;

    struct Landing {
        IndexPath indexPath;
        std::optional<lightmorph::Rect> rect;
    };

    explicit CollectionViewDropCoordinator(const DragSession &session) : session_(session) {}

    const DragSession &session_;
    std::vector<Item> items_;
    std::optional<IndexPath> destination_;
    CollectionViewDropProposal proposal_;
    std::vector<std::optional<Landing>> landings_;
};

// What the user drops on a collection view, or a table.
class CollectionViewDropDelegate {
    public:
    virtual ~CollectionViewDropDelegate() = default;

    virtual bool canHandleDropSession(CollectionView &, const DragSession &) {
        return true;
    }

    // As the drag moves. The destination is the item under it, the end of the last section after the last
    // one, or empty where there is none.
    virtual CollectionViewDropProposal dropSessionDidUpdate(
        CollectionView &collectionView,
        const DragSession &session,
        const std::optional<IndexPath> &destinationIndexPath
    ) = 0;

    // On the desktop, what is seen of an item once it has been over the view for a moment, such as the cell
    // that it would be. It needs a size; without a background it casts no shadow. Null leaves it as it is.
    virtual std::shared_ptr<View> viewForDraggedItem(CollectionView &, const DragItem &) {
        return nullptr;
    }

    virtual void performDrop(CollectionView &collectionView, CollectionViewDropCoordinator &coordinator) = 0;

    virtual void dropSessionDidEnter(CollectionView &, const DragSession &) {}

    virtual void dropSessionDidExit(CollectionView &, const DragSession &) {}

    virtual void dropSessionDidEnd(CollectionView &, const DragSession &) {}
};
} // namespace morphglass
