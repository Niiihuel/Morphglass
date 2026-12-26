//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Colors/Internal/ControlColors.h"
#include "Source/Views/CollectionView/Internal/CollectionViewDragAndDropState.h"
#include "Source/Views/CollectionView/Internal/CollectionViewState.h"
#include "Source/Views/ScrollView/Internal/Autoscroll.h"
#include "Morphglass/Views/CollectionViewListCell/CollectionViewListCell.h"
#include <algorithm>
#include <cmath>

namespace morphglass {
namespace {
// What is seen of an item in its place while it is dragged elsewhere.
constexpr double draggedAlpha = 0.5;
// A drag this near an edge scrolls.
constexpr double scrollZone = 44;
// Of a row while it is dragged: that of the inset grouped lists.
constexpr double liftedRowRadius = 26;
// Of the line that marks a place on the desktop, measured on macOS 27.
constexpr double markerThickness = 2;
// Rows without anything to compare with.
constexpr double defaultGap = 44;

// Fills the room for what is dragged.
class GapCell final : public CollectionViewCell {
    public:
    lightmorph::Size size{0, defaultGap};

    lightmorph::Size sizeThatFits(lightmorph::Size proposal) const override {
        return {size.width > 0 ? size.width : proposal.width, size.height};
    }
};

double stepFor(double position, double start, double end) {
    const auto depth = [](double distance) {
        return 22 - (22 + detail::autoscrollInset) * std::max(0.0, distance) / scrollZone;
    };
    const double back = detail::autoscrollStep(depth(position - start));
    const double forward = detail::autoscrollStep(depth(end - position));
    return forward > 0 && forward >= back ? forward : -back;
}
} // namespace

// MARK: - Collection view

CollectionView::DragAndDrop &CollectionView::dragAndDrop() {
    if (!dragAndDrop_) {
        dragAndDrop_ = std::make_shared<DragAndDrop>(*this);
        dragAndDrop_->install();
    }
    return *dragAndDrop_;
}

std::shared_ptr<CollectionViewDragDelegate> CollectionView::dragDelegate() const {
    return dragAndDrop_ ? dragAndDrop_->dragDelegate.lock() : nullptr;
}

void CollectionView::setDragDelegate(const std::shared_ptr<CollectionViewDragDelegate> &delegate) {
    dragAndDrop().dragDelegate = delegate;
}

std::shared_ptr<CollectionViewDropDelegate> CollectionView::dropDelegate() const {
    return dragAndDrop_ ? dragAndDrop_->dropDelegate.lock() : nullptr;
}

void CollectionView::setDropDelegate(const std::shared_ptr<CollectionViewDropDelegate> &delegate) {
    dragAndDrop().dropDelegate = delegate;
}

bool CollectionView::isDragInteractionEnabled() const {
    return !dragAndDrop_ || dragAndDrop_->enabled;
}

void CollectionView::setDragInteractionEnabled(bool enabled) {
    dragAndDrop().enabled = enabled;
    dragAndDrop_->drag->setEnabled(enabled);
}

bool CollectionView::hasActiveDrag() const {
    return dragAndDrop_ && dragAndDrop_->state != CellDragState::None;
}

bool CollectionView::hasActiveDrop() const {
    return dragAndDrop_ && dragAndDrop_->over;
}

void CollectionView::openGap(const IndexPath &indexPath, lightmorph::Size size) {
    if (!cellRegistrations_.contains(detail::collectionView::gapIdentifier)) {
        registerCell(detail::collectionView::gapIdentifier, [] { return std::make_shared<GapCell>(); });
    }
    resetPrefetchState();
    performMovementUpdates([&] {
        interactiveMovement_ = std::make_unique<InteractiveMovement>();
        interactiveMovement_->currentIndexPath = indexPath;
        interactiveMovement_->gap = size;
        insertItemsAtIndexPaths({indexPath});
    });
}

std::optional<lightmorph::Size> CollectionView::gapSizeAtIndexPath(const IndexPath &indexPath) const {
    return interactiveMovement_ && interactiveMovement_->gap &&
                   interactiveMovement_->currentIndexPath == indexPath
               ? interactiveMovement_->gap
               : std::nullopt;
}

// MARK: - Cells

void CollectionView::DragAndDrop::install() {
    const auto self = view.dragAndDrop_;
    drag = std::make_shared<DragInteraction>(self);
    view.addInteraction(drag);
    view.addInteraction(std::make_shared<DropInteraction>(self));
}

void CollectionView::DragAndDrop::dress(CollectionViewCell &cell, const IndexPath &indexPath) const {
    if (const auto size = view.gapSizeAtIndexPath(indexPath)) {
        if (auto *gap = dynamic_cast<GapCell *>(&cell)) {
            gap->size = *size;
        }
        return;
    }
    const auto known = view.dataSourceIndexPathForPresentationIndexPath(indexPath);
    const bool dragged = std::ranges::find(sources, known) != sources.end();
    double alpha = 1;
    if (dragged && state == CellDragState::Dragging) {
        // It is the room for itself, or stays where it was. On the desktop rows stay as they are, and the
        // items of a grid leave their place.
        if (marksPlace()) {
            alpha = dynamic_cast<CollectionViewListCell *>(&cell) ? 1 : 0;
        } else {
            alpha = view.interactiveMovement_ && known == view.interactiveMovement_->originalIndexPath
                        ? 0
                        : draggedAlpha;
        }
    }
    cell.dragAlpha_ = alpha;
    if (const auto &attributes = cell.layoutAttributes()) {
        cell.setAlpha(attributes->alpha() * alpha);
    }
    cell.setDragState(
        dragged ? state : CellDragState::None,
        !over           ? CellDropState::None
        : into == known ? CellDropState::Targeted
                        : CellDropState::NotTargeted
    );
}

void CollectionView::DragAndDrop::dressVisibleCells() const {
    for (const auto &cell : view.visibleCells()) {
        if (const auto &attributes = cell->layoutAttributes()) {
            dress(*cell, attributes->indexPath());
        }
    }
}

bool CollectionView::DragAndDrop::keeps(const std::shared_ptr<CollectionViewCell> &cell) {
    if (state == CellDragState::None || std::ranges::find(liftedCells, cell) == liftedCells.end()) {
        return false;
    }
    cell->dragAlpha_ = 0;
    View::performWithoutAnimation([&] { cell->setAlpha(0); });
    return true;
}

// MARK: - Drag

std::vector<DragItem>
CollectionView::DragAndDrop::itemsForBeginningDrag(DragInteraction &, lightmorph::Point location) {
    const auto delegate = dragDelegate.lock();
    const auto indexPath = delegate ? view.indexPathForItemAtPoint(location) : std::nullopt;
    if (!indexPath || view.interactiveMovement_ || state != CellDragState::None) {
        return {};
    }
    std::vector<IndexPath> indexPaths{*indexPath};
    const auto selected = view.indexPathsForSelectedItems();
    if (std::ranges::find(selected, *indexPath) != selected.end()) {
        std::ranges::copy_if(selected, std::back_inserter(indexPaths), [&](const auto &other) {
            return other != *indexPath;
        });
    }
    std::vector<DragItem> items;
    sources.clear();
    for (const auto &path : indexPaths) {
        for (auto &item : delegate->itemsForBeginningDrag(view, path)) {
            items.push_back(std::move(item));
            sources.push_back(path);
        }
        if (items.empty()) {
            break;
        }
    }
    return items;
}

std::optional<TargetedPreview>
CollectionView::DragAndDrop::previewForLiftingItem(DragInteraction &interaction, const DragItem &item) {
    const auto index = static_cast<size_t>(&item - interaction.session()->items().data());
    const auto cell = view.cellForItemAtIndexPath(sources[index]);
    // One cell may have several items.
    if (!cell || std::ranges::find(liftedCells, cell) != liftedCells.end()) {
        return std::nullopt;
    }
    liftedCells.push_back(cell);
    const auto delegate = dragDelegate.lock();
    auto parameters =
        delegate ? delegate->dragPreviewParametersForItemAtIndexPath(view, sources[index]) : std::nullopt;
    if (!parameters && marksPlace() && std::dynamic_pointer_cast<CollectionViewListCell>(cell)) {
        // Only what the row says.
        return TargetedPreview(cell->contentView(), {.shadowPath = lightmorph::Path()});
    }
    if (!parameters && std::dynamic_pointer_cast<CollectionViewListCell>(cell)) {
        parameters = PreviewParameters{
            .liftedCornerRadius = std::min(liftedRowRadius, cell->bounds().size.height / 2)
        };
        // A row that draws no background would be seen through.
        const auto &own = cell->backgroundConfiguration();
        const auto background = own ? own : cell->automaticBackgroundConfiguration();
        if (!background || !background->backgroundColor) {
            parameters->backgroundColor = view.backgroundColor();
        }
    }
    return TargetedPreview(cell, parameters.value_or(PreviewParameters{}));
}

bool CollectionView::DragAndDrop::allowsMoveOperation(DragInteraction &) {
    const auto delegate = dragDelegate.lock();
    return !delegate || delegate->dragAllowsMoveOperation(view);
}

void CollectionView::DragAndDrop::willLiftItems(DragInteraction &, DragSession &session) {
    lifted_ = &session;
    state = CellDragState::Lifting;
    dressVisibleCells();
}

void CollectionView::DragAndDrop::sessionWillBegin(DragInteraction &, DragSession &session) {
    state = CellDragState::Dragging;
    if (const auto delegate = dragDelegate.lock()) {
        delegate->dragSessionWillBegin(view, session);
    }
    dressVisibleCells();
}

void CollectionView::DragAndDrop::sessionWillEnd(
    DragInteraction &, DragSession &session, DropOperation operation
) {
    if (operation != DropOperation::Cancel) {
        sources.clear();
    }
    if (const auto delegate = dragDelegate.lock()) {
        delegate->dragSessionWillEnd(view, session, operation);
    }
    dressVisibleCells();
}

void CollectionView::DragAndDrop::sessionDidEnd(
    DragInteraction &, DragSession &session, DropOperation operation
) {
    state = CellDragState::None;
    lifted_ = nullptr;
    sources.clear();
    for (const auto &cell : std::exchange(liftedCells, {})) {
        // Those that were kept only to be seen.
        if (cell->superview() && !view.subviewManager_->visibleViews().containsView(cell.get()) &&
            !view.subviewManager_->isViewInReuseQueue(cell.get())) {
            view.reuseCell(cell, false);
        }
    }
    dressVisibleCells();
    if (const auto delegate = dragDelegate.lock()) {
        delegate->dragSessionDidEnd(view, session, operation);
    }
}

// MARK: - Drop

bool CollectionView::DragAndDrop::reorders(const DragSession &session) const {
    const auto source = view.dataSource();
    return isOwn(session) && sources.size() == 1 && source &&
           source->canMoveItemAtIndexPath(view, sources.front());
}

bool CollectionView::DragAndDrop::canHandleSession(DropInteraction &, const DragSession &session) {
    const auto delegate = dropDelegate.lock();
    return delegate ? delegate->canHandleDropSession(view, session) : reorders(session);
}

void CollectionView::DragAndDrop::sessionDidEnter(DropInteraction &, const DragSession &session) {
    over = &session;
    if (const auto delegate = dropDelegate.lock()) {
        delegate->dropSessionDidEnter(view, session);
    }
}

DropOperation CollectionView::DragAndDrop::sessionDidUpdate(DropInteraction &, const DragSession &session) {
    over = &session;
    update();
    const auto step = scrollStep();
    if ((step.x != 0 || step.y != 0) && !tick) {
        tick = 0;
        view.setNeedsAnimationUpdate();
    }
    return proposal.operation;
}

std::optional<IndexPath> CollectionView::DragAndDrop::destination(lightmorph::Point point) const {
    if (const auto indexPath = view.indexPathForItemAtPoint(point)) {
        return indexPath;
    }
    const size_t sections = view.collectionViewData_->numberOfSections();
    if (sections == 0) {
        return std::nullopt;
    }
    // After the last one.
    const size_t section = sections - 1;
    const size_t count = view.collectionViewData_->numberOfItemsInSection(section);
    if (count == 0) {
        return IndexPath{section, 0};
    }
    const auto last = view.collectionViewData_->layoutAttributesForItemAtIndexPath({section, count - 1});
    if (!last) {
        return std::nullopt;
    }
    const auto frame = last->frame();
    const bool below = point.y >= frame.origin.y + frame.size.height;
    const bool after = point.y >= frame.origin.y && point.x >= frame.origin.x + frame.size.width;
    if (!below && !after) {
        return marksPlace() ? nearestItem(point) : std::nullopt;
    }
    // The room is one of them already, and so is an item that moves within the section.
    const bool counted = view.interactiveMovement_
                             ? view.interactiveMovement_->currentIndexPath.section == section
                             : over && isOwn(*over) && !sources.empty() && sources.front().section == section;
    return IndexPath{section, counted ? count - 1 : count};
}

std::optional<IndexPath> CollectionView::DragAndDrop::nearestItem(lightmorph::Point point) const {
    std::optional<IndexPath> nearest;
    double least = 0;
    for (const auto &cell : view.visibleCells()) {
        const auto &attributes = cell->layoutAttributes();
        if (!attributes) {
            continue;
        }
        const auto frame = attributes->frame();
        const double distance = std::hypot(
            point.x - std::clamp(point.x, frame.origin.x, frame.origin.x + frame.size.width),
            point.y - std::clamp(point.y, frame.origin.y, frame.origin.y + frame.size.height)
        );
        if (!nearest || distance < least) {
            nearest = attributes->indexPath();
            least = distance;
        }
    }
    return nearest;
}

void CollectionView::DragAndDrop::update() {
    const auto point = over ? over->locationInView(view.shared_from_this()) : std::nullopt;
    if (!point) {
        return;
    }
    const auto delegate = dropDelegate.lock();
    const auto target = destination(*point);
    const auto &movement = view.interactiveMovement_;
    if (target && movement && *target == movement->currentIndexPath) {
        // Over the room it has.
        return;
    }
    // The items as the data source has them: whoever answers does not know about the room.
    const auto known =
        target ? std::optional(view.dataSourceIndexPathForPresentationIndexPath(*target)) : std::nullopt;
    proposal = delegate ? delegate->dropSessionDidUpdate(view, *over, known)
                        : CollectionViewDropProposal{
                              DropOperation::Move, CollectionViewDropIntent::InsertAtDestinationIndexPath
                          };
    const bool takes = proposal.operation == DropOperation::Copy || proposal.operation == DropOperation::Move;
    if (takes && target && proposal.intent == CollectionViewDropIntent::InsertAtDestinationIndexPath) {
        if (marksPlace()) {
            markPlace(*target, *point);
        } else {
            makeRoom(*target, *point);
        }
    } else {
        unmarkPlace();
        if (movement) {
            view.cancelInteractiveMovement();
        }
    }
    into = takes && proposal.intent == CollectionViewDropIntent::InsertIntoDestinationIndexPath
               ? known
               : std::nullopt;
    dressVisibleCells();
}

void CollectionView::DragAndDrop::makeRoom(const IndexPath &indexPath, lightmorph::Point point) {
    // It is its own room.
    const bool moves = movesOwnItem();
    if (view.interactiveMovement_ && view.interactiveMovement_->gap.has_value() == moves) {
        view.cancelInteractiveMovement();
    }
    if (!view.interactiveMovement_ && moves) {
        view.resetPrefetchState();
        view.interactiveMovement_ = std::make_unique<InteractiveMovement>();
        view.interactiveMovement_->originalIndexPath = sources.front();
        view.interactiveMovement_->currentIndexPath = sources.front();
    }
    if (view.interactiveMovement_) {
        const auto target = moves ? retargeted(indexPath) : indexPath;
        if (target != view.interactiveMovement_->currentIndexPath) {
            view.moveInteractively(target, point, view.interactiveMovement_->targetPosition);
            view.interactiveMovement_->targetPosition = point;
        }
        return;
    }
    // As large as the one it takes the place of, or the last.
    const size_t count = view.collectionViewData_->numberOfItemsInSection(indexPath.section);
    const auto neighbor = count > 0 ? view.collectionViewData_->layoutAttributesForItemAtIndexPath(
                                          {indexPath.section, std::min(indexPath.item, count - 1)}
                                      )
                                    : nullptr;
    view.openGap(indexPath, neighbor ? neighbor->size() : lightmorph::Size{0, defaultGap});
}

IndexPath CollectionView::DragAndDrop::retargeted(const IndexPath &indexPath) const {
    const auto observer = view.delegate();
    return observer ? observer->targetIndexPathForMoveFromItemAtIndexPath(view, sources.front(), indexPath)
                          .value_or(indexPath)
                    : indexPath;
}

bool CollectionView::DragAndDrop::marksPlace() const {
    return view.traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Mac;
}

void CollectionView::DragAndDrop::markPlace(const IndexPath &indexPath, lightmorph::Point point) {
    const size_t section = indexPath.section;
    const size_t count = view.collectionViewData_->numberOfItemsInSection(section);
    const auto frameOf = [&](size_t item) -> std::optional<lightmorph::Rect> {
        const auto attributes =
            item < count ? view.collectionViewData_->layoutAttributesForItemAtIndexPath({section, item})
                         : nullptr;
        return attributes ? std::optional(attributes->frame()) : std::nullopt;
    };
    const size_t nearest = std::min(indexPath.item, count > 0 ? count - 1 : 0);
    const auto frame = frameOf(nearest);
    if (!frame) {
        // There is nothing to be beside of.
        unmarkPlace();
        marked = IndexPath{section, 0};
        return;
    }
    // Items beside each other have a vertical line between them.
    const auto sharesLine = [&](const std::optional<lightmorph::Rect> &other) {
        const double middle = frame->origin.y + frame->size.height / 2;
        return other && middle > other->origin.y && middle < other->origin.y + other->size.height;
    };
    const auto previous = nearest > 0 ? frameOf(nearest - 1) : std::nullopt;
    const auto next = frameOf(nearest + 1);
    const bool vertical = sharesLine(previous) || sharesLine(next);
    const bool after =
        indexPath.item > nearest || (vertical ? point.x > frame->origin.x + frame->size.width / 2
                                              : point.y > frame->origin.y + frame->size.height / 2);
    size_t item = nearest + (after ? 1 : 0);
    if (movesOwnItem()) {
        const auto &source = sources.front();
        const bool leaves = source.section == section && source.item < item;
        const auto target = retargeted({section, item - (leaves ? 1 : 0)});
        marked = target;
        if (target != IndexPath{section, item - (leaves ? 1 : 0)}) {
            // The line goes where the delegate says.
            const bool precedes = source.section == target.section && source.item < target.item;
            const auto other = view.collectionViewData_->layoutAttributesForItemAtIndexPath(
                {target.section,
                 std::min(target.item, view.collectionViewData_->numberOfItemsInSection(target.section) - 1)}
            );
            showMarker(other ? other->frame() : *frame, std::nullopt, vertical, precedes);
            return;
        }
    } else {
        marked = IndexPath{section, item};
    }
    showMarker(*frame, after ? next : previous, vertical, after);
}

void CollectionView::DragAndDrop::showMarker(
    lightmorph::Rect frame, const std::optional<lightmorph::Rect> &neighbor, bool vertical, bool after
) {
    // Half way to the item on the other side, if there is one in the same line.
    const auto between = [&](double start, double length, double otherStart, double otherLength) {
        const double edge = after ? start + length : start;
        const double other = after ? otherStart : otherStart + otherLength;
        const bool follows = neighbor && (after ? other >= edge : other <= edge);
        return (follows ? (edge + other) / 2 : edge) - markerThickness / 2;
    };
    const auto other = neighbor.value_or(lightmorph::Rect{});
    auto line = frame;
    if (vertical) {
        line.origin.x = between(frame.origin.x, frame.size.width, other.origin.x, other.size.width);
        line.size.width = markerThickness;
    } else {
        line.origin.y = between(frame.origin.y, frame.size.height, other.origin.y, other.size.height);
        line.size.height = markerThickness;
    }
    // It jumps from one place to the next, as on the Mac.
    View::performWithoutAnimation([&] {
        if (!marker) {
            marker = std::make_shared<View>();
            marker->setUserInteractionEnabled(false);
            marker->layer()->setName("DropMarker");
        }
        const auto tint = view.tintColor();
        marker->setBackgroundColor(tint == Color::tintColor() ? detail::selectedContentColor() : tint);
        marker->setFrame(line);
        // Over the cells that came since.
        if (view.subviews().empty() || view.subviews().back() != marker) {
            view.addSubview(marker);
        }
    });
}

void CollectionView::DragAndDrop::unmarkPlace() {
    marked.reset();
    if (marker) {
        marker->removeFromSuperview();
    }
}

void CollectionView::DragAndDrop::sessionDidExit(DropInteraction &, const DragSession &session) {
    over = nullptr;
    into.reset();
    tick.reset();
    proposal = {};
    unmarkPlace();
    view.cancelInteractiveMovement();
    dressVisibleCells();
    if (const auto delegate = dropDelegate.lock()) {
        delegate->dropSessionDidExit(view, session);
    }
}

std::shared_ptr<View> CollectionView::DragAndDrop::viewForDraggedItem(
    DropInteraction &, const DragItem &item, const DragSession &
) {
    const auto delegate = dropDelegate.lock();
    return delegate ? delegate->viewForDraggedItem(view, item) : nullptr;
}

void CollectionView::DragAndDrop::performDrop(DropInteraction &, const DragSession &session) {
    const auto lifetime = view.shared_from_this();
    const auto delegate = dropDelegate.lock();
    if (!delegate && marked) {
        // The rows make room now, as those of a delegate do when it changes them.
        makeRoom(*marked, {});
    }
    CollectionViewDropCoordinator coordinator(session);
    coordinator.proposal_ = proposal;
    coordinator.destination_ = view.interactiveMovement_
                                   ? std::optional(view.interactiveMovement_->currentIndexPath)
                               : marked ? marked
                                        : into;
    unmarkPlace();
    for (size_t index = 0; index < session.items().size(); ++index) {
        coordinator.items_.push_back(
            {session.items()[index],
             isOwn(session) && index < sources.size() ? std::optional(sources[index]) : std::nullopt}
        );
    }
    coordinator.landings_.resize(session.items().size());
    tick.reset();
    into.reset();
    over = nullptr;
    if (delegate) {
        // The items go from where they are to where they are after the changes: those that made room stay.
        view.cancelInteractiveMovement();
        delegate->performDrop(view, coordinator);
    } else if (view.interactiveMovement_) {
        coordinator.dropItemToItemAtIndexPath(0, view.interactiveMovement_->currentIndexPath);
        view.endInteractiveMovement();
    }
    sources.clear();
    landings = std::move(coordinator.landings_);
    view.layoutIfNeeded();
    View::performWithoutAnimation([this] { dressVisibleCells(); });
}

std::optional<TargetedPreview> CollectionView::DragAndDrop::previewForDroppingItem(
    DropInteraction &, const DragItem &item, const DragSession &session
) {
    const auto index = static_cast<size_t>(&item - session.items().data());
    const auto landing = index < landings.size() ? landings[index] : std::nullopt;
    const auto cell = landing ? view.cellForItemAtIndexPath(landing->indexPath) : nullptr;
    const auto attributes =
        landing ? view.collectionViewData_->layoutAttributesForItemAtIndexPath(landing->indexPath) : nullptr;
    if (!cell || !attributes) {
        return std::nullopt;
    }
    auto frame = attributes->frame();
    std::shared_ptr<View> place = cell;
    if (!landing->rect && marksPlace() && std::dynamic_pointer_cast<CollectionViewListCell>(cell)) {
        // The row is there already, for what it says.
        place = cell->contentView();
        const auto size = place->bounds().size;
        frame = {
            frame.origin.x + place->center().x - size.width / 2,
            frame.origin.y + place->center().y - size.height / 2,
            size.width,
            size.height
        };
    }
    const auto rect = landing->rect.value_or(lightmorph::Rect{0, 0, frame.size.width, frame.size.height});
    if (landing->rect) {
        place = std::make_shared<View>();
        place->setBounds({0, 0, rect.size.width, rect.size.height});
        landingViews.push_back(place);
    }
    // The cell may be on its way there.
    return TargetedPreview(
        place,
        {},
        {.container = view.weak_from_this(),
         .center = {
             frame.origin.x + rect.origin.x + rect.size.width / 2,
             frame.origin.y + rect.origin.y + rect.size.height / 2
         }}
    );
}

void CollectionView::DragAndDrop::concludeDrop(DropInteraction &, const DragSession &) {
    landings.clear();
    landingViews.clear();
    View::performWithoutAnimation([this] { dressVisibleCells(); });
}

void CollectionView::DragAndDrop::sessionDidEnd(DropInteraction &, const DragSession &session) {
    over = nullptr;
    unmarkPlace();
    landings.clear();
    landingViews.clear();
    View::performWithoutAnimation([this] { dressVisibleCells(); });
    if (const auto delegate = dropDelegate.lock()) {
        delegate->dropSessionDidEnd(view, session);
    }
}

// MARK: - Scrolling

lightmorph::Point CollectionView::DragAndDrop::scrollStep() const {
    const auto point = over ? over->locationInView(view.shared_from_this()) : std::nullopt;
    if (!point) {
        return {};
    }
    const auto offset = view.contentOffset();
    const auto size = view.bounds().size;
    const auto insets = view.adjustedContentInset();
    const auto least = view.minimumContentOffset();
    const auto most = view.maximumContentOffset();
    const auto along = [](double step, double offset, double least, double most) {
        return std::clamp(offset + step, std::min(least, offset), std::max(most, offset)) - offset;
    };
    lightmorph::Point step;
    if (view.contentScrollsAlongYAxis()) {
        step.y = stepFor(point->y, offset.y + insets.top_, offset.y + size.height - insets.bottom_);
        step.y = along(step.y, offset.y, least.y, most.y);
    }
    if (view.contentScrollsAlongXAxis()) {
        step.x = stepFor(point->x, offset.x + insets.left_, offset.x + size.width - insets.right_);
        step.x = along(step.x, offset.x, least.x, most.x);
    }
    return step;
}

bool CollectionView::DragAndDrop::scrollAtEdges(double timestamp) {
    if (!tick) {
        return false;
    }
    if (!std::isfinite(timestamp)) {
        return true;
    }
    // The first frame only starts the clock.
    if (*tick == 0) {
        tick = timestamp;
    }
    bool moved = false;
    while (timestamp - *tick >= detail::autoscrollTick) {
        const auto step = scrollStep();
        if (step.x == 0 && step.y == 0) {
            tick.reset();
            break;
        }
        *tick += detail::autoscrollTick;
        const auto offset = view.contentOffset();
        view.setContentOffset({offset.x + step.x, offset.y + step.y});
        moved = true;
    }
    if (moved) {
        // Another item is under the drag.
        update();
    }
    return tick.has_value();
}
} // namespace morphglass
