//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/TableView/TableView.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Source/Colors/Internal/ControlColors.h"
#include "Source/Views/CollectionViewList/Internal/SwipeActionController/SwipeActionController.h"
#include "Source/Views/ScrollView/Internal/Autoscroll.h"
#include "Source/Views/CollectionViewList/Internal/ListLayoutSection.h"
#include "Source/Views/TableView/Internal/IndexView.h"
#include "Morphglass/Application/WindowScene.h"
#include "Morphglass/Gestures/LongPressGestureRecognizer/LongPressGestureRecognizer.h"
#include "Morphglass/Views/CollectionViewCompositionalLayout/CollectionViewCompositionalLayout.h"
#include <algorithm>
#include <cmath>

namespace morphglass {
namespace {
const std::string tableHeaderKind = "Morphglass.TableHeader";
const std::string tableFooterKind = "Morphglass.TableFooter";
const std::string titleIdentifier = "Morphglass.TableTitle";
const std::string viewIdentifier = "Morphglass.TableBoundary";

CollectionViewScrollPosition collectionPosition(TableViewScrollPosition position) {
    switch (position) {
        case TableViewScrollPosition::None:
            break;
        case TableViewScrollPosition::Top:
            return CollectionViewScrollPosition::Top;
        case TableViewScrollPosition::Middle:
            return CollectionViewScrollPosition::CenteredVertically;
        case TableViewScrollPosition::Bottom:
            return CollectionViewScrollPosition::Bottom;
    }
    return CollectionViewScrollPosition::None;
}

// Shows a view the table does not make: its header and footer, and a delegate's section views.
class HostView final : public CollectionReusableView {
    public:
    void show(const std::shared_ptr<View> &view, std::optional<double> height) {
        if (view_ != view) {
            if (view_ && view_->superview().get() == this) {
                view_->removeFromSuperview();
            }
            view_ = view;
            if (view) {
                addSubview(view);
            }
        }
        height_ = height;
        setNeedsLayout();
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        return {size.width, height_ ? *height_ : view_ ? view_->sizeThatFits(size).height : 0};
    }

    protected:
    void layoutSubviews() override {
        CollectionReusableView::layoutSubviews();
        if (view_) {
            view_->setFrame(bounds());
        }
    }

    private:
    std::shared_ptr<View> view_;
    std::optional<double> height_;
};
} // namespace

namespace detail::tableView {
class TableLayout final : public CollectionViewCompositionalLayout {
    public:
    // The table makes its layout before itself, and owns it.
    explicit TableLayout(std::shared_ptr<TableView *> table = std::make_shared<TableView *>(nullptr))
        : CollectionViewCompositionalLayout(
              [table](size_t section, const CollectionLayoutEnvironment &environment) {
                  // The rows of a Mac and of a television are those of their lists.
                  const auto idiom = environment.traitCollection.userInterfaceIdiom;
                  const bool lists = idiom == UserInterfaceIdiom::Mac || idiom == UserInterfaceIdiom::TV;
                  return detail::list::ListLayoutSection::make(
                      (*table)->listConfiguration(section),
                      environment,
                      !lists && !(*table)->hasListMetrics_,
                      (*table)->rowHeight()
                  );
              }
          ),
          table_(std::move(table)) {}

    void setTable(TableView *table) {
        *table_ = table;
    }

    std::optional<Color> defaultBackgroundColor() const override {
        return detail::surfaceColor((*table_)->style() != TableViewStyle::Plain);
    }

    std::shared_ptr<CollectionViewLayoutAttributes>
    initialLayoutAttributesForAppearingItemAtIndexPath(const IndexPath &indexPath) override {
        return moved(
            CollectionViewCompositionalLayout::initialLayoutAttributesForAppearingItemAtIndexPath(indexPath),
            inserted_.contains(indexPath)
        );
    }

    std::shared_ptr<CollectionViewLayoutAttributes>
    finalLayoutAttributesForDisappearingItemAtIndexPath(const IndexPath &indexPath) override {
        return moved(
            CollectionViewCompositionalLayout::finalLayoutAttributesForDisappearingItemAtIndexPath(indexPath),
            deleted_.contains(indexPath)
        );
    }

    void prepareForCollectionViewUpdates(const std::vector<CollectionViewUpdateItem> &items) override {
        inserted_.clear();
        deleted_.clear();
        for (const auto &item : items) {
            if (item.updateAction() == CollectionUpdateAction::Insert && item.indexPathAfterUpdate()) {
                inserted_.insert(*item.indexPathAfterUpdate());
            } else if (
                item.updateAction() == CollectionUpdateAction::Delete && item.indexPathBeforeUpdate()
            ) {
                deleted_.insert(*item.indexPathBeforeUpdate());
            }
        }
        CollectionViewCompositionalLayout::prepareForCollectionViewUpdates(items);
    }

    void finalizeCollectionViewUpdates() override {
        CollectionViewCompositionalLayout::finalizeCollectionViewUpdates();
        inserted_.clear();
        deleted_.clear();
    }

    TableViewRowAnimation animation = TableViewRowAnimation::Automatic;

    private:
    // Where a row comes from or goes to, beside its place.
    std::shared_ptr<CollectionViewLayoutAttributes>
    moved(std::shared_ptr<CollectionViewLayoutAttributes> attributes, bool animates) const {
        if (!attributes || !animates) {
            return attributes;
        }
        const auto size = attributes->size();
        lightmorph::Point offset;
        switch (animation) {
            case TableViewRowAnimation::Left:
                offset.x = -size.width;
                break;
            case TableViewRowAnimation::Right:
                offset.x = size.width;
                break;
            case TableViewRowAnimation::Top:
                offset.y = -size.height;
                break;
            case TableViewRowAnimation::Bottom:
                offset.y = size.height;
                break;
            default:
                return attributes;
        }
        attributes->setCenter({attributes->center().x + offset.x, attributes->center().y + offset.y});
        return attributes;
    }

    std::shared_ptr<TableView *> table_;
    std::set<IndexPath> inserted_;
    std::set<IndexPath> deleted_;
};

// The table as the collection view's data source and delegate: it asks the table's and answers for them.
class TableContent final : public CollectionViewDataSource, public CollectionViewDelegate {
    public:
    explicit TableContent(TableView &table) : table_(table) {}

    std::weak_ptr<TableViewDataSource> source;
    std::weak_ptr<TableViewDelegate> receiver;

    size_t numberOfSections(CollectionView &) override {
        const auto data = source.lock();
        return data ? data->numberOfSections(table_) : 0;
    }

    size_t numberOfItemsInSection(CollectionView &, size_t section) override {
        const auto data = source.lock();
        return data ? data->numberOfRowsInSection(table_, section) : 0;
    }

    std::shared_ptr<CollectionViewCell>
    cellForItemAtIndexPath(CollectionView &, const IndexPath &indexPath) override {
        const auto data = source.lock();
        const auto cell = data ? data->cellForRowAtIndexPath(table_, indexPath) : nullptr;
        if (cell) {
            table_.giveControls(*cell, indexPath);
        }
        return cell;
    }

    std::shared_ptr<View> sectionView(size_t section, bool header) const {
        const auto delegate = receiver.lock();
        return !delegate ? nullptr
               : header  ? delegate->viewForHeaderInSection(table_, section)
                         : delegate->viewForFooterInSection(table_, section);
    }

    std::optional<double> sectionHeight(size_t section, bool header) const {
        const auto delegate = receiver.lock();
        return !delegate ? std::nullopt
               : header  ? delegate->heightForHeaderInSection(table_, section)
                         : delegate->heightForFooterInSection(table_, section);
    }

    std::string title(size_t section, bool header) const {
        const auto data = source.lock();
        return !data    ? std::string()
               : header ? data->titleForHeaderInSection(table_, section)
                        : data->titleForFooterInSection(table_, section);
    }

    // Whether the section has a header or footer. A delegate's view is asked for once more when the table
    // shows it, so it is only counted here.
    bool shows(size_t section, bool header) {
        const Request request(*this, {});
        return !title(section, header).empty() || sectionHeight(section, header).value_or(0) > 0 ||
               sectionView(section, header);
    }

    std::shared_ptr<CollectionReusableView> viewForSupplementaryElementOfKind(
        CollectionView &view, const std::string &kind, const IndexPath &indexPath
    ) override {
        if (kind == tableHeaderKind || kind == tableFooterKind) {
            const auto host = std::static_pointer_cast<HostView>(
                view.dequeueReusableSupplementaryView(kind, viewIdentifier, indexPath)
            );
            host->show(kind == tableHeaderKind ? table_.headerView_ : table_.footerView_, std::nullopt);
            return host;
        }
        const bool header = kind == CollectionElementKindSectionHeader;
        const auto height = sectionHeight(indexPath.section, header);
        {
            const Request request(*this, {{kind, indexPath}});
            if (const auto custom = sectionView(indexPath.section, header)) {
                if (const auto own = std::dynamic_pointer_cast<TableViewHeaderFooterView>(custom);
                    own && own == requested_) {
                    own->height_ = height;
                    return own;
                }
                const auto host = std::static_pointer_cast<HostView>(
                    view.dequeueReusableSupplementaryView(kind, viewIdentifier, indexPath)
                );
                host->show(custom, height);
                return host;
            }
        }
        const auto label = std::static_pointer_cast<TableViewHeaderFooterView>(
            view.dequeueReusableSupplementaryView(kind, titleIdentifier, indexPath)
        );
        auto content = label->defaultContentConfiguration();
        content.text = title(indexPath.section, header);
        label->setContentConfiguration(std::make_shared<ListContentConfiguration>(content));
        label->height_ = height;
        return label;
    }

    // While the delegate is asked for a section's view, it may dequeue one.
    std::shared_ptr<TableViewHeaderFooterView> dequeue(const std::string &identifier) {
        if (!request_) {
            // Only counted: any view answers.
            return std::make_shared<TableViewHeaderFooterView>();
        }
        requested_ = std::static_pointer_cast<TableViewHeaderFooterView>(
            table_.dequeueReusableSupplementaryView(request_->first, identifier, request_->second)
        );
        return requested_;
    }

    bool canMoveItemAtIndexPath(CollectionView &, const IndexPath &indexPath) override {
        const auto data = source.lock();
        return data && data->canMoveRowAtIndexPath(table_, indexPath);
    }

    void moveItemAtIndexPath(CollectionView &, const IndexPath &from, const IndexPath &to) override {
        if (const auto data = source.lock()) {
            data->moveRowAtIndexPath(table_, from, to);
        }
    }

    std::optional<IndexPath> targetIndexPathForMoveFromItemAtIndexPath(
        CollectionView &, const IndexPath &from, const IndexPath &to
    ) override {
        const auto delegate = receiver.lock();
        return delegate ? delegate->targetIndexPathForMoveFromRowAtIndexPath(table_, from, to) : std::nullopt;
    }

    bool shouldHighlightItemAtIndexPath(CollectionView &, const IndexPath &indexPath) override {
        const auto delegate = receiver.lock();
        return !delegate || delegate->shouldHighlightRowAtIndexPath(table_, indexPath);
    }

    bool shouldSelectItemAtIndexPath(CollectionView &, const IndexPath &indexPath) override {
        const auto delegate = receiver.lock();
        const auto chosen = delegate ? delegate->willSelectRowAtIndexPath(table_, indexPath)
                                     : std::optional<IndexPath>(indexPath);
        if (chosen == indexPath) {
            return true;
        }
        if (chosen) {
            table_.selectRowAtIndexPath(*chosen, true, TableViewScrollPosition::None);
            delegate->didSelectRowAtIndexPath(table_, *chosen);
        }
        return false;
    }

    void didSelectItemAtIndexPath(CollectionView &, const IndexPath &indexPath) override {
        if (const auto delegate = receiver.lock()) {
            delegate->didSelectRowAtIndexPath(table_, indexPath);
        }
    }

    void didDeselectItemAtIndexPath(CollectionView &, const IndexPath &indexPath) override {
        if (const auto delegate = receiver.lock()) {
            delegate->didDeselectRowAtIndexPath(table_, indexPath);
        }
    }

    void willDisplayCell(CollectionView &, CollectionViewCell &cell, const IndexPath &indexPath) override {
        const auto delegate = receiver.lock();
        if (auto *row = dynamic_cast<TableViewCell *>(&cell); delegate && row) {
            delegate->willDisplayCell(table_, *row, indexPath);
        }
    }

    void
    didEndDisplayingCell(CollectionView &, CollectionViewCell &cell, const IndexPath &indexPath) override {
        const auto delegate = receiver.lock();
        if (auto *row = dynamic_cast<TableViewCell *>(&cell); delegate && row) {
            delegate->didEndDisplayingCell(table_, *row, indexPath);
        }
    }

    bool implementsContextMenuConfiguration() const override {
        const auto delegate = receiver.lock();
        return delegate && delegate->implementsContextMenuConfiguration();
    }

    std::shared_ptr<ContextMenuConfiguration> contextMenuConfigurationForItemsAtIndexPaths(
        CollectionView &, const std::vector<IndexPath> &indexPaths, lightmorph::Point point
    ) override {
        const auto delegate = receiver.lock();
        return delegate && !indexPaths.empty()
                   ? delegate->contextMenuConfigurationForRowAtIndexPath(table_, indexPaths.front(), point)
                   : nullptr;
    }

    TableViewCellEditingStyle editingStyle(const IndexPath &indexPath) const {
        const auto data = source.lock();
        if (!data || !data->canEditRowAtIndexPath(table_, indexPath)) {
            return TableViewCellEditingStyle::None;
        }
        const auto delegate = receiver.lock();
        return delegate ? delegate->editingStyleForRowAtIndexPath(table_, indexPath)
                        : TableViewCellEditingStyle::Delete;
    }

    std::optional<SwipeActionsConfiguration> swipeActions(const IndexPath &indexPath, bool leading) const {
        const auto delegate = receiver.lock();
        if (table_.isEditing() && (leading || !table_.confirmsDeletion_)) {
            return std::nullopt;
        }
        if (delegate && !table_.confirmsDeletion_) {
            if (auto actions =
                    leading
                        ? delegate->leadingSwipeActionsConfigurationForRowAtIndexPath(table_, indexPath)
                        : delegate->trailingSwipeActionsConfigurationForRowAtIndexPath(table_, indexPath)) {
                return actions;
            }
        }
        if (leading || editingStyle(indexPath) != TableViewCellEditingStyle::Delete) {
            return std::nullopt;
        }
        const auto weak = std::weak_ptr(table_.shared_from_this());
        const auto deletion = std::make_shared<ContextualAction>(
            ContextualActionStyle::Destructive,
            delegate ? delegate->titleForDeleteConfirmationButtonForRowAtIndexPath(table_, indexPath)
                     : Localization::text("Delete"),
            [weak, indexPath, data = source](const auto &, const auto &, const auto &completion) {
                const auto table = weak.lock();
                if (const auto rows = data.lock(); table && rows) {
                    rows->commitEditingStyle(*table, TableViewCellEditingStyle::Delete, indexPath);
                }
                completion(true);
            }
        );
        return SwipeActionsConfiguration{{deletion}};
    }

    private:
    struct Request {
        Request(TableContent &content, std::optional<std::pair<std::string, IndexPath>> request)
            : content_(content) {
            content.request_ = std::move(request);
            content.requested_.reset();
        }

        ~Request() {
            content_.request_.reset();
        }

        TableContent &content_;
    };

    TableView &table_;
    std::optional<std::pair<std::string, IndexPath>> request_;
    std::shared_ptr<TableViewHeaderFooterView> requested_;
};
} // namespace detail::tableView

using detail::tableView::IndexView;
using detail::tableView::TableContent;
using detail::tableView::TableLayout;

TableView::TableView(TableViewStyle style)
    : CollectionView(std::make_shared<TableLayout>()), style_(style),
      content_(std::make_shared<TableContent>(*this)),
      tableLayout_(std::static_pointer_cast<TableLayout>(collectionViewLayout())) {
    layer()->setName("TableView");
    tableLayout_->setTable(this);
    for (const auto &kind : {CollectionElementKindSectionHeader, CollectionElementKindSectionFooter}) {
        registerSupplementaryViewClass<TableViewHeaderFooterView>(kind, titleIdentifier);
        registerSupplementaryViewClass<HostView>(kind, viewIdentifier);
    }
    registerSupplementaryViewClass<HostView>(tableHeaderKind, viewIdentifier);
    registerSupplementaryViewClass<HostView>(tableFooterKind, viewIdentifier);
}

TableView::~TableView() = default;

std::shared_ptr<TableViewDataSource> TableView::dataSource() const {
    return content_->source.lock();
}

void TableView::setDataSource(const std::shared_ptr<TableViewDataSource> &dataSource) {
    content_->source = dataSource;
    CollectionView::setDataSource(nullptr);
    if (dataSource) {
        CollectionView::setDataSource(content_);
    }
    reloadSectionIndexTitles();
}

std::shared_ptr<TableViewDelegate> TableView::delegate() const {
    return content_->receiver.lock();
}

void TableView::setDelegate(const std::shared_ptr<TableViewDelegate> &delegate) {
    if (const auto previous = content_->receiver.lock()) {
        removeScrollObserver(previous);
    }
    content_->receiver = delegate;
    CollectionView::setDelegate(nullptr);
    CollectionView::setDelegate(content_);
    if (delegate) {
        addScrollObserver(delegate);
    }
    reloadData();
}

CollectionLayoutListConfiguration TableView::listConfiguration(size_t section) {
    using Appearance = CollectionLayoutListAppearance;
    CollectionLayoutListConfiguration configuration(
        style_ == TableViewStyle::Plain     ? Appearance::Plain
        : style_ == TableViewStyle::Grouped ? Appearance::Grouped
                                            : Appearance::InsetGrouped
    );
    // The layout gives the list its color while it has none of its own.
    if (const Color own = backgroundColor();
        own != Color::clear() && own != detail::surfaceColor(style_ != TableViewStyle::Plain)) {
        configuration.backgroundColor = own;
    }
    if (content_->shows(section, true)) {
        configuration.headerMode = CollectionLayoutListHeaderMode::Supplementary;
    }
    if (content_->shows(section, false)) {
        configuration.footerMode = CollectionLayoutListFooterMode::Supplementary;
    }
    configuration.showsSeparators = separatorStyle_ == TableViewCellSeparatorStyle::SingleLine;
    configuration.separatorConfiguration.color = separatorColor_;
    configuration.separatorConfiguration.topSeparatorInsets = separatorInset_;
    configuration.separatorConfiguration.bottomSeparatorInsets = separatorInset_;
    const auto actions = [weak = std::weak_ptr(content_)](bool leading) {
        return [weak, leading](const IndexPath &indexPath) -> std::optional<SwipeActionsConfiguration> {
            const auto content = weak.lock();
            return content ? content->swipeActions(indexPath, leading) : std::nullopt;
        };
    };
    configuration.leadingSwipeActionsConfigurationProvider = actions(true);
    configuration.trailingSwipeActionsConfigurationProvider = actions(false);
    return configuration;
}

// MARK: - Appearance

void TableView::invalidateRows() {
    tableLayout_->invalidateLayout();
    setNeedsLayout();
}

void TableView::setRowHeight(std::optional<double> height) {
    if (std::exchange(rowHeight_, height) != height) {
        reloadData();
    }
}

void TableView::setSeparatorStyle(TableViewCellSeparatorStyle style) {
    if (std::exchange(separatorStyle_, style) != style) {
        invalidateRows();
    }
}

void TableView::setSeparatorColor(Color color) {
    separatorColor_ = std::move(color);
    invalidateRows();
}

void TableView::setSeparatorInset(std::optional<DirectionalEdgeInsets> inset) {
    if (std::exchange(separatorInset_, inset) != inset) {
        invalidateRows();
    }
}

void TableView::setTableHeaderView(std::shared_ptr<View> view) {
    headerView_ = std::move(view);
    updateBoundaryViews();
}

void TableView::setTableFooterView(std::shared_ptr<View> view) {
    footerView_ = std::move(view);
    updateBoundaryViews();
}

void TableView::updateBoundaryViews() {
    using Dimension = CollectionLayoutDimension;
    auto configuration = tableLayout_->configuration();
    configuration.boundarySupplementaryItems.clear();
    const auto add = [&](const std::shared_ptr<View> &view, const std::string &kind, RectAlignment edge) {
        if (!view) {
            return;
        }
        const double height = view->bounds().size.height;
        configuration.boundarySupplementaryItems.push_back(
            CollectionLayoutBoundarySupplementaryItem::make(
                {Dimension::fractionalWidth(1),
                 height > 0 ? Dimension::absolute(height) : Dimension::estimated(44)},
                kind,
                edge
            )
        );
    };
    add(headerView_, tableHeaderKind, RectAlignment::Top);
    add(footerView_, tableFooterKind, RectAlignment::Bottom);
    tableLayout_->setConfiguration(std::move(configuration));
    reloadData();
}

// MARK: - Cells

void TableView::registerCell(const std::string &reuseIdentifier, TableCellFactory factory) {
    CollectionView::registerCell(reuseIdentifier, [factory = std::move(factory)] { return factory(); });
}

std::shared_ptr<TableViewCell>
TableView::dequeueReusableCell(const std::string &reuseIdentifier, const IndexPath &indexPath) {
    return std::dynamic_pointer_cast<TableViewCell>(
        CollectionView::dequeueReusableCell(reuseIdentifier, indexPath)
    );
}

void TableView::registerHeaderFooterView(const std::string &reuseIdentifier, HeaderFooterFactory factory) {
    for (const auto &kind : {CollectionElementKindSectionHeader, CollectionElementKindSectionFooter}) {
        registerSupplementaryView(kind, reuseIdentifier, [factory] { return factory(); });
    }
}

std::shared_ptr<TableViewHeaderFooterView>
TableView::dequeueReusableHeaderFooterView(const std::string &reuseIdentifier) {
    return content_->dequeue(reuseIdentifier);
}

std::shared_ptr<TableViewCell> TableView::cellForRowAtIndexPath(const IndexPath &indexPath) {
    return std::dynamic_pointer_cast<TableViewCell>(cellForItemAtIndexPath(indexPath));
}

void TableView::scrollToRowAtIndexPath(
    const IndexPath &indexPath, TableViewScrollPosition position, bool animated
) {
    scrollToItemAtIndexPath(indexPath, collectionPosition(position), animated);
}

void TableView::giveControls(TableViewCell &cell, const IndexPath &indexPath) {
    const auto delegate = content_->receiver.lock();
    TableViewCell::RowControls controls;
    controls.editingStyle = content_->editingStyle(indexPath);
    controls.moves = content_->canMoveItemAtIndexPath(*this, indexPath);
    controls.selectsSeveral = allowsMultipleSelectionDuringEditing();
    controls.height = delegate ? delegate->heightForRowAtIndexPath(*this, indexPath) : std::nullopt;
    if (!controls.height) {
        controls.height = rowHeight_;
    }
    const auto weakTable = std::weak_ptr(shared_from_this());
    const auto weakCell =
        std::weak_ptr(std::static_pointer_cast<TableViewCell>(cell.View::shared_from_this()));
    controls.edit = [weakTable, weakCell] {
        const auto table = weakTable.lock();
        if (const auto cell = weakCell.lock(); table && cell) {
            table->editRow(*cell);
        }
    };
    controls.showDetail = [weakTable, weakCell] {
        const auto table = weakTable.lock();
        const auto cell = weakCell.lock();
        const auto delegate = table ? table->delegate() : nullptr;
        const auto indexPath = cell && delegate ? table->indexPathForCell(cell) : std::nullopt;
        if (indexPath) {
            delegate->accessoryButtonTappedForRowWithIndexPath(*table, *indexPath);
        }
    };
    cell.setRowControls(std::move(controls));
}

// MARK: - Updates

void TableView::animateRows(TableViewRowAnimation animation, const std::function<void()> &updates) {
    tableLayout_->animation = animation;
    if (animation == TableViewRowAnimation::None) {
        View::performWithoutAnimation([&] {
            updates();
            layoutIfNeeded();
        });
        return;
    }
    updates();
}

void TableView::insertRowsAtIndexPaths(
    const std::vector<IndexPath> &indexPaths, TableViewRowAnimation animation
) {
    animateRows(animation, [&] { insertItemsAtIndexPaths(indexPaths); });
}

void TableView::deleteRowsAtIndexPaths(
    const std::vector<IndexPath> &indexPaths, TableViewRowAnimation animation
) {
    animateRows(animation, [&] { deleteItemsAtIndexPaths(indexPaths); });
}

void TableView::reloadRowsAtIndexPaths(
    const std::vector<IndexPath> &indexPaths, TableViewRowAnimation animation
) {
    animateRows(animation, [&] { reloadItemsAtIndexPaths(indexPaths); });
}

// MARK: - Selection and editing

std::optional<IndexPath> TableView::indexPathForSelectedRow() const {
    const auto selected = indexPathsForSelectedItems();
    return selected.empty() ? std::nullopt : std::optional(selected.front());
}

void TableView::selectRowAtIndexPath(
    const std::optional<IndexPath> &indexPath, bool animated, TableViewScrollPosition position
) {
    selectItemAtIndexPath(indexPath, animated, collectionPosition(position));
}

bool TableView::contentTakesTouch(lightmorph::Point point) const {
    return isEditing() && std::ranges::any_of(visibleCells(), [&](const auto &cell) {
               const auto row = std::dynamic_pointer_cast<CollectionViewListCell>(cell);
               const auto inside = row ? convertPointToView(point, row) : std::nullopt;
               return inside && row->reorderControlContains(*inside);
           });
}

void TableView::setEditing(bool editing, bool animated) {
    if (editing == isEditing()) {
        // A row that shows its actions counts as being edited.
        if (const auto &swipe = swipeActionController(); swipe && swipe->cell() && !editing) {
            animated ? swipe->dismiss() : swipe->reset();
        }
        return;
    }
    if (editing && !reorder_) {
        // A touch on a reorder control picks the row up at once.
        reorder_ = std::make_shared<LongPressGestureRecognizer>();
        // A finger that leaves the control before this scrolls the table. Pointers do not scroll by dragging.
        const auto weakPress = std::weak_ptr(reorder_);
        reorder_->setShouldReceive([weakPress](const PointerEvent &event) {
            if (const auto press = weakPress.lock()) {
                press->setMinimumPressDuration(event.kind == PointerKind::IndirectPointer ? 0 : 0.15);
            }
            return true;
        });
        reorder_->addTarget(shared_from_this(), &TableView::dragRow);
        const auto weak = std::weak_ptr(shared_from_this());
        const auto weakGesture = std::weak_ptr(reorder_);
        reorder_->setShouldBegin([weak, weakGesture] {
            const auto table = weak.lock();
            const auto gesture = weakGesture.lock();
            const auto point = table && gesture ? gesture->locationInView(table) : std::nullopt;
            return point && table->contentTakesTouch(*point);
        });
        addGestureRecognizer(reorder_);
    }
    if (reorder_) {
        reorder_->setEnabled(editing);
    }
    if (swipeActionController()) {
        swipeActionController()->reset();
    }
    const auto change = [&] {
        CollectionView::setEditing(editing);
        layoutIfNeeded();
    };
    if (animated) {
        View::animateSpring(0.3, 0, 0, 0, {}, change);
    } else {
        change();
    }
}

void TableView::editRow(TableViewCell &cell) {
    const auto shared = std::static_pointer_cast<TableViewCell>(cell.View::shared_from_this());
    const auto indexPath = indexPathForCell(shared);
    if (!indexPath) {
        return;
    }
    if (cell.editingStyle() == TableViewCellEditingStyle::Insert) {
        if (const auto source = dataSource()) {
            source->commitEditingStyle(*this, TableViewCellEditingStyle::Insert, *indexPath);
        }
        return;
    }
    confirmsDeletion_ = true;
    auto actions = content_->swipeActions(*indexPath, false);
    confirmsDeletion_ = false;
    if (const auto controller = swipeActionController(); controller && actions) {
        controller->open(shared, std::move(*actions));
    }
}

struct TableView::RowDrag {
    double height = 0;
    // From the finger to the middle of the row.
    double grab = 0;
    // When the last tick of the scrolling at an edge was due.
    std::optional<double> tick;
};

double TableView::moveDraggedRow() {
    const auto point = rowDrag_ ? reorder_->locationInView(shared_from_this()) : std::nullopt;
    if (!point) {
        return 0;
    }
    const auto insets = adjustedContentInset();
    const double top = contentOffset().y + insets.top_;
    const double bottom = contentOffset().y + bounds().size.height - insets.bottom_;
    const double center = std::clamp(point->y + rowDrag_->grab, top, std::max(top, bottom));
    // Rows only move up and down.
    updateInteractiveMovementTargetPosition({bounds().size.width / 2, center});
    const double first = -insets.top_;
    const double last = std::max(first, contentSize().height + insets.bottom_ - bounds().size.height);
    const double up = detail::autoscrollStep(top - (center - rowDrag_->height / 2));
    const double down = detail::autoscrollStep(center + rowDrag_->height / 2 - bottom);
    if (down > 0 && contentOffset().y < last) {
        return std::min(down, last - contentOffset().y);
    }
    return up > 0 && contentOffset().y > first ? -std::min(up, contentOffset().y - first) : 0;
}

bool TableView::advanceAnimations(double timestamp) {
    const bool scrolls = CollectionView::advanceAnimations(timestamp);
    if (!rowDrag_ || !rowDrag_->tick) {
        return scrolls;
    }
    if (std::isfinite(timestamp)) {
        // The first frame only starts the clock.
        if (*rowDrag_->tick == 0) {
            rowDrag_->tick = timestamp;
        }
        while (rowDrag_->tick && timestamp - *rowDrag_->tick >= detail::autoscrollTick) {
            const double step = moveDraggedRow();
            if (step == 0) {
                rowDrag_->tick.reset();
                return scrolls;
            }
            *rowDrag_->tick += detail::autoscrollTick;
            setContentOffset({contentOffset().x, contentOffset().y + step});
        }
        moveDraggedRow();
    }
    return true;
}

void TableView::dragRow(GestureRecognizer &recognizer) {
    const auto point = recognizer.locationInView(shared_from_this());
    switch (recognizer.state()) {
        case GestureState::Began:
            if (const auto indexPath = point ? indexPathForItemAtPoint(*point) : std::nullopt) {
                const auto cell = cellForRowAtIndexPath(*indexPath);
                if (cell && beginInteractiveMovementForItemAtIndexPath(*indexPath)) {
                    rowDrag_ =
                        std::make_unique<RowDrag>(cell->bounds().size.height, cell->center().y - point->y);
                }
            }
            break;
        case GestureState::Changed:
            if (moveDraggedRow() != 0 && !rowDrag_->tick) {
                rowDrag_->tick = 0;
                setNeedsAnimationUpdate();
            }
            break;
        case GestureState::Ended:
            rowDrag_.reset();
            endInteractiveMovement();
            break;
        case GestureState::Cancelled:
        case GestureState::Failed:
            rowDrag_.reset();
            cancelInteractiveMovement();
            break;
        case GestureState::Possible:
            break;
    }
}

// MARK: - Index

void TableView::reloadSectionIndexTitles() {
    const auto source = dataSource();
    auto titles = source ? source->sectionIndexTitles(*this) : std::vector<std::string>();
    if (titles.empty()) {
        if (index_) {
            index_->removeFromSuperview();
            index_.reset();
        }
        return;
    }
    if (!index_) {
        index_ = std::make_shared<IndexView>();
        index_->setColor(indexColor_);
        index_->setHandler([weak = std::weak_ptr(shared_from_this())](size_t index) {
            const auto table = weak.lock();
            const auto source = table ? table->dataSource() : nullptr;
            if (!source || index >= table->index_->titles().size()) {
                return;
            }
            const auto &title = table->index_->titles()[index];
            const size_t section = source->sectionForSectionIndexTitle(*table, title, index);
            if (section < table->numberOfSections() && table->numberOfRowsInSection(section) > 0) {
                table->scrollToRowAtIndexPath({section, 0}, TableViewScrollPosition::Top, false);
                // The index moves with the visible rows before the touch is located in it again.
                table->layoutIfNeeded();
            }
        });
        addSubview(index_);
    }
    index_->setTitles(std::move(titles));
    setNeedsLayout();
}

void TableView::setSectionIndexColor(std::optional<Color> color) {
    indexColor_ = std::move(color);
    if (index_) {
        index_->setColor(indexColor_);
    }
}

void TableView::layoutSubviews() {
    CollectionView::layoutSubviews();
    if (!index_) {
        return;
    }
    // The index stays beside the visible rows while they scroll.
    const auto visible = bounds();
    const auto inset = adjustedContentInset();
    const auto safe = safeAreaInsets();
    // It keeps away from the round corners of the screen.
    const auto scene = window() ? window()->windowScene() : nullptr;
    const double bottom =
        std::max(inset.bottom_, scene && safe.bottom > 0 ? scene->displayCornerRadius() : 0);
    const double room = std::max(0.0, visible.size.height - inset.top_ - bottom);
    const auto size = index_->sizeThatFits({visible.size.width, room});
    const bool reversed =
        effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const double x = reversed ? safe.left : visible.size.width - safe.right - size.width;
    index_->setFrame(
        {visible.origin.x + x,
         visible.origin.y + inset.top_ + (room - size.height) / 2,
         size.width,
         size.height}
    );
}
} // namespace morphglass
