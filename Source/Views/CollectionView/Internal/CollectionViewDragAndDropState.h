//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Interactions/DragInteraction/DragInteraction.h"
#include "Morphglass/Interactions/DropInteraction/DropInteraction.h"
#include "Morphglass/Views/CollectionView/CollectionView.h"
#include "Morphglass/Views/CollectionView/CollectionViewCell.h"
#include "Morphglass/Views/CollectionView/CollectionViewDragAndDrop.h"
#include <map>
#include <set>

namespace morphglass {
namespace detail::collectionView {
// The cells that fill the room for what is dragged.
inline const std::string gapIdentifier = "MorphglassDropGap";
} // namespace detail::collectionView

// The drags that begin in a collection view and those that come over it.
struct CollectionView::DragAndDrop final : DragInteractionDelegate, DropInteractionDelegate {
    explicit DragAndDrop(CollectionView &owner) : view(owner) {}

    void install();

    // How a cell looks while its item, or another over it, is dragged.
    void dress(CollectionViewCell &cell, const IndexPath &indexPath) const;

    void dressVisibleCells() const;

    // Whether the cell is seen under the finger. If so it stays in the window, although its item does not
    // need it.
    bool keeps(const std::shared_ptr<CollectionViewCell> &cell);

    // Scrolls when the drag is near an edge. Whether it needs more frames.
    bool scrollAtEdges(double timestamp);

    // MARK: DragInteractionDelegate

    std::vector<DragItem>
    itemsForBeginningDrag(DragInteraction &interaction, lightmorph::Point location) override;
    std::optional<TargetedPreview>
    previewForLiftingItem(DragInteraction &interaction, const DragItem &item) override;
    bool allowsMoveOperation(DragInteraction &interaction) override;
    void willLiftItems(DragInteraction &interaction, DragSession &session) override;
    void sessionWillBegin(DragInteraction &interaction, DragSession &session) override;
    void sessionWillEnd(DragInteraction &, DragSession &session, DropOperation operation) override;
    void sessionDidEnd(DragInteraction &, DragSession &session, DropOperation operation) override;

    // MARK: DropInteractionDelegate

    bool canHandleSession(DropInteraction &, const DragSession &session) override;
    void sessionDidEnter(DropInteraction &, const DragSession &session) override;
    DropOperation sessionDidUpdate(DropInteraction &, const DragSession &session) override;
    void sessionDidExit(DropInteraction &, const DragSession &session) override;
    std::shared_ptr<View>
    viewForDraggedItem(DropInteraction &, const DragItem &item, const DragSession &session) override;
    void performDrop(DropInteraction &, const DragSession &session) override;
    std::optional<TargetedPreview>
    previewForDroppingItem(DropInteraction &, const DragItem &item, const DragSession &session) override;
    void concludeDrop(DropInteraction &, const DragSession &session) override;
    void sessionDidEnd(DropInteraction &, const DragSession &session) override;

    // The drag comes from this view.
    bool isOwn(const DragSession &session) const {
        return lifted_ == &session;
    }

    // An item of this view that its data source moves, for whoever has no drop delegate.
    bool reorders(const DragSession &session) const;

    // The displayed index path to insert at, or of the item under the drag.
    std::optional<IndexPath> destination(lightmorph::Point point) const;

    // Between the items is where a line goes.
    std::optional<IndexPath> nearestItem(lightmorph::Point point) const;

    void makeRoom(const IndexPath &indexPath, lightmorph::Point point);

    // On the desktop the items stay where they are, and a line marks the place between them.
    bool marksPlace() const;

    void markPlace(const IndexPath &indexPath, lightmorph::Point point);

    // Between the item and its neighbor, or at its edge without one.
    void showMarker(
        lightmorph::Rect frame, const std::optional<lightmorph::Rect> &neighbor, bool vertical, bool after
    );

    void unmarkPlace();

    // One item of this view that moves, which leaves its place for the one it goes to.
    bool movesOwnItem() const {
        return isOwn(*over) && sources.size() == 1 && proposal.operation == DropOperation::Move;
    }

    // Where the delegate wants an item of this view that moves.
    IndexPath retargeted(const IndexPath &indexPath) const;

    void update();

    // How far to scroll in a tick.
    lightmorph::Point scrollStep() const;

    CollectionView &view;
    std::weak_ptr<CollectionViewDragDelegate> dragDelegate;
    std::weak_ptr<CollectionViewDropDelegate> dropDelegate;
    std::shared_ptr<DragInteraction> drag;
    bool enabled = true;

    // Where the items that are lifted are, as the data source has them. Empty once they are dropped.
    // shortcut: they do not follow the changes made to the view meanwhile, until an application needs it.
    std::vector<IndexPath> sources;
    std::vector<std::shared_ptr<CollectionViewCell>> liftedCells;
    CellDragState state = CellDragState::None;
    // The drag over this view.
    const DragSession *over = nullptr;
    CollectionViewDropProposal proposal;
    // Where the line is: to insert at once the item that moves is not where it was.
    std::optional<IndexPath> marked;
    std::shared_ptr<View> marker;
    // The item that would take the drag, as the data source has it.
    std::optional<IndexPath> into;
    std::vector<std::optional<CollectionViewDropCoordinator::Landing>> landings;
    std::vector<std::shared_ptr<View>> landingViews;
    // When the last tick of the scrolling was due.
    std::optional<double> tick;

    private:
    const DragSession *lifted_ = nullptr;
};
} // namespace morphglass
