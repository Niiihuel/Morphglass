//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Menus/SwipeActionsConfiguration/SwipeActionsConfiguration.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Morphglass/Views/CollectionView/CollectionView.h"
#include "Morphglass/Views/CollectionViewList/CollectionLayoutListConfiguration.h"
#include "Morphglass/Views/TableView/TableViewCell.h"

namespace morphglass {
class LongPressGestureRecognizer;
class TableView;

namespace detail::tableView {
class IndexView;
class TableContent;
class TableLayout;
} // namespace detail::tableView

enum class TableViewStyle { Plain, Grouped, InsetGrouped };

enum class TableViewCellSeparatorStyle { None, SingleLine };

enum class TableViewScrollPosition { None, Top, Middle, Bottom };

enum class TableViewRowAnimation { Fade, Right, Left, Top, Bottom, None, Middle, Automatic };

class TableViewDataSource {
    public:
    virtual ~TableViewDataSource() = default;

    virtual size_t numberOfSections(TableView &) {
        return 1;
    }

    virtual size_t numberOfRowsInSection(TableView &tableView, size_t section) = 0;

    // Must return a cell obtained from dequeueReusableCell.
    virtual std::shared_ptr<TableViewCell>
    cellForRowAtIndexPath(TableView &tableView, const IndexPath &indexPath) = 0;

    // An empty title shows no header or footer.
    virtual std::string titleForHeaderInSection(TableView &, size_t) {
        return {};
    }

    virtual std::string titleForFooterInSection(TableView &, size_t) {
        return {};
    }

    // Whether the row can be deleted or inserted at. Return true along with commitEditingStyle.
    virtual bool canEditRowAtIndexPath(TableView &, const IndexPath &) {
        return false;
    }

    // The person confirmed a deletion or tapped an insertion: change the data, then call the table's
    // deleteRowsAtIndexPaths or insertRowsAtIndexPaths.
    virtual void commitEditingStyle(TableView &, TableViewCellEditingStyle, const IndexPath &) {}

    virtual bool canMoveRowAtIndexPath(TableView &, const IndexPath &) {
        return false;
    }

    virtual void moveRowAtIndexPath(TableView &, const IndexPath &, const IndexPath &) {}

    // The short titles of the index along the trailing edge; none shows no index.
    virtual std::vector<std::string> sectionIndexTitles(TableView &) {
        return {};
    }

    virtual size_t sectionForSectionIndexTitle(TableView &, const std::string &, size_t index) {
        return index;
    }
};

class TableViewDelegate : public ScrollViewDelegate {
    public:
    // Empty uses the table's rowHeight.
    virtual std::optional<double> heightForRowAtIndexPath(TableView &, const IndexPath &) {
        return std::nullopt;
    }

    // A view in place of the title, such as a dequeued TableViewHeaderFooterView.
    virtual std::shared_ptr<View> viewForHeaderInSection(TableView &, size_t) {
        return nullptr;
    }

    virtual std::shared_ptr<View> viewForFooterInSection(TableView &, size_t) {
        return nullptr;
    }

    // Empty uses the height that fits the header or footer.
    virtual std::optional<double> heightForHeaderInSection(TableView &, size_t) {
        return std::nullopt;
    }

    virtual std::optional<double> heightForFooterInSection(TableView &, size_t) {
        return std::nullopt;
    }

    virtual bool shouldHighlightRowAtIndexPath(TableView &, const IndexPath &) {
        return true;
    }

    // The row to select instead, or none.
    virtual std::optional<IndexPath> willSelectRowAtIndexPath(TableView &, const IndexPath &indexPath) {
        return indexPath;
    }

    virtual void didSelectRowAtIndexPath(TableView &, const IndexPath &) {}

    virtual void didDeselectRowAtIndexPath(TableView &, const IndexPath &) {}

    virtual void accessoryButtonTappedForRowWithIndexPath(TableView &, const IndexPath &) {}

    virtual TableViewCellEditingStyle editingStyleForRowAtIndexPath(TableView &, const IndexPath &) {
        return TableViewCellEditingStyle::Delete;
    }

    virtual std::string titleForDeleteConfirmationButtonForRowAtIndexPath(TableView &, const IndexPath &) {
        return Localization::text("Delete");
    }

    // Without an answer, a row that can be deleted offers its deletion at the trailing edge.
    virtual std::optional<SwipeActionsConfiguration>
    leadingSwipeActionsConfigurationForRowAtIndexPath(TableView &, const IndexPath &) {
        return std::nullopt;
    }

    virtual std::optional<SwipeActionsConfiguration>
    trailingSwipeActionsConfigurationForRowAtIndexPath(TableView &, const IndexPath &) {
        return std::nullopt;
    }

    virtual void willDisplayCell(TableView &, TableViewCell &, const IndexPath &) {}

    virtual void didEndDisplayingCell(TableView &, TableViewCell &, const IndexPath &) {}

    virtual std::optional<IndexPath>
    targetIndexPathForMoveFromRowAtIndexPath(TableView &, const IndexPath &, const IndexPath &) {
        return std::nullopt;
    }

    // Override along with the configuration's provider to give rows menus.
    virtual bool implementsContextMenuConfiguration() const {
        return false;
    }

    virtual std::shared_ptr<ContextMenuConfiguration>
    contextMenuConfigurationForRowAtIndexPath(TableView &, const IndexPath &, lightmorph::Point) {
        return nullptr;
    }
};

// One column of rows in sections, scrolled vertically. It lays out, reuses and updates its rows as a
// collection view with a list layout; the item of an index path is the row.
class TableView : public CollectionView {
    public:
    using TableCellFactory = std::function<std::shared_ptr<TableViewCell>()>;
    using HeaderFooterFactory = std::function<std::shared_ptr<TableViewHeaderFooterView>()>;

    explicit TableView(TableViewStyle style = TableViewStyle::Plain);

    ~TableView() override;

    std::shared_ptr<TableView> shared_from_this() {
        return std::static_pointer_cast<TableView>(View::shared_from_this());
    }

    TableViewStyle style() const {
        return style_;
    }

    std::shared_ptr<TableViewDataSource> dataSource() const;

    void setDataSource(const std::shared_ptr<TableViewDataSource> &dataSource);

    std::shared_ptr<TableViewDelegate> delegate() const;

    void setDelegate(const std::shared_ptr<TableViewDelegate> &delegate);

    // MARK: Appearance

    // The height of rows the delegate gives none; empty fits their content.
    std::optional<double> rowHeight() const {
        return rowHeight_;
    }

    void setRowHeight(std::optional<double> height);

    TableViewCellSeparatorStyle separatorStyle() const {
        return separatorStyle_;
    }

    void setSeparatorStyle(TableViewCellSeparatorStyle style);

    const Color &separatorColor() const {
        return separatorColor_;
    }

    void setSeparatorColor(Color color);

    // Empty aligns the separators with the text.
    const std::optional<DirectionalEdgeInsets> &separatorInset() const {
        return separatorInset_;
    }

    void setSeparatorInset(std::optional<DirectionalEdgeInsets> inset);

    // A view above the first section, as tall as its frame or, with none, as its sizeThatFits.
    const std::shared_ptr<View> &tableHeaderView() const {
        return headerView_;
    }

    void setTableHeaderView(std::shared_ptr<View> view);

    const std::shared_ptr<View> &tableFooterView() const {
        return footerView_;
    }

    void setTableFooterView(std::shared_ptr<View> view);

    // MARK: Cells

    void registerCell(const std::string &reuseIdentifier, TableCellFactory factory);

    std::shared_ptr<TableViewCell>
    dequeueReusableCell(const std::string &reuseIdentifier, const IndexPath &indexPath);

    void registerHeaderFooterView(const std::string &reuseIdentifier, HeaderFooterFactory factory);

    // Only from the delegate's viewForHeaderInSection and viewForFooterInSection.
    std::shared_ptr<TableViewHeaderFooterView>
    dequeueReusableHeaderFooterView(const std::string &reuseIdentifier);

    std::shared_ptr<TableViewCell> cellForRowAtIndexPath(const IndexPath &indexPath);

    std::optional<IndexPath> indexPathForRowAtPoint(lightmorph::Point point) {
        return indexPathForItemAtPoint(point);
    }

    std::vector<IndexPath> indexPathsForVisibleRows() const {
        return indexPathsForVisibleItems();
    }

    size_t numberOfRowsInSection(size_t section) {
        return numberOfItemsInSection(section);
    }

    void scrollToRowAtIndexPath(const IndexPath &indexPath, TableViewScrollPosition position, bool animated);

    // MARK: Updates

    void insertRowsAtIndexPaths(
        const std::vector<IndexPath> &indexPaths,
        TableViewRowAnimation animation = TableViewRowAnimation::Automatic
    );

    void deleteRowsAtIndexPaths(
        const std::vector<IndexPath> &indexPaths,
        TableViewRowAnimation animation = TableViewRowAnimation::Automatic
    );

    void reloadRowsAtIndexPaths(
        const std::vector<IndexPath> &indexPaths,
        TableViewRowAnimation animation = TableViewRowAnimation::Automatic
    );

    void moveRowAtIndexPath(const IndexPath &indexPath, const IndexPath &newIndexPath) {
        moveItemAtIndexPath(indexPath, newIndexPath);
    }

    // MARK: Selection and editing

    std::optional<IndexPath> indexPathForSelectedRow() const;

    std::vector<IndexPath> indexPathsForSelectedRows() const {
        return indexPathsForSelectedItems();
    }

    void selectRowAtIndexPath(
        const std::optional<IndexPath> &indexPath, bool animated, TableViewScrollPosition position
    );

    void deselectRowAtIndexPath(const IndexPath &indexPath, bool animated) {
        deselectItemAtIndexPath(indexPath, animated);
    }

    // Leaving editing also closes a row that shows its swipe actions.
    void setEditing(bool editing, bool animated = false);

    // MARK: Index

    void reloadSectionIndexTitles();

    void setSectionIndexColor(std::optional<Color> color);

    bool advanceAnimations(double timestamp) override;

    protected:
    void layoutSubviews() override;

    // Whether the rows and headers measure what a collection view's list gives them, as those of SwiftUI do.
    bool hasListMetrics_ = false;

    private:
    friend class detail::tableView::IndexView;
    friend class detail::tableView::TableContent;
    friend class detail::tableView::TableLayout;

    CollectionLayoutListConfiguration listConfiguration(size_t section);

    void updateBoundaryViews();

    void invalidateRows();

    void giveControls(TableViewCell &cell, const IndexPath &indexPath);

    void editRow(TableViewCell &cell);

    void dragRow(GestureRecognizer &recognizer);

    // A reorder control is within the reach of the scroll indicator.
    bool contentTakesTouch(lightmorph::Point point) const override;

    // Takes the row to the finger, and says how far each tick of the scrolling at an edge goes.
    double moveDraggedRow();

    // Runs the updates with the rows entering or leaving as the animation says.
    void animateRows(TableViewRowAnimation animation, const std::function<void()> &updates);

    TableViewStyle style_;
    std::shared_ptr<detail::tableView::TableContent> content_;
    std::shared_ptr<detail::tableView::TableLayout> tableLayout_;
    std::shared_ptr<detail::tableView::IndexView> index_;
    std::shared_ptr<LongPressGestureRecognizer> reorder_;
    struct RowDrag;
    std::unique_ptr<RowDrag> rowDrag_;
    std::shared_ptr<View> headerView_;
    std::shared_ptr<View> footerView_;
    std::optional<double> rowHeight_;
    TableViewCellSeparatorStyle separatorStyle_ = TableViewCellSeparatorStyle::SingleLine;
    Color separatorColor_ = Color::separator();
    std::optional<DirectionalEdgeInsets> separatorInset_;
    std::optional<Color> indexColor_;
    bool confirmsDeletion_ = false;
};
} // namespace morphglass
