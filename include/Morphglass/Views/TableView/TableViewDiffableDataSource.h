//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/CollectionViewDiffableDataSource/CollectionViewDiffableDataSource.h"
#include "Morphglass/Views/TableView/TableView.h"

namespace morphglass {
// A table's data source that displays snapshots and animates the differences between them. Derive from it to
// give the sections titles or let rows be edited. The table holds it weakly, so keep a reference.
template <class SectionIdentifier, class ItemIdentifier>
class TableViewDiffableDataSource : public TableViewDataSource {
    public:
    using Rows = CollectionViewDiffableDataSource<SectionIdentifier, ItemIdentifier>;
    using Snapshot = typename Rows::Snapshot;
    using CellProvider =
        std::function<std::shared_ptr<TableViewCell>(TableView &, const IndexPath &, const ItemIdentifier &)>;

    // Set the data source on the table afterwards.
    TableViewDiffableDataSource(const std::shared_ptr<TableView> &tableView, CellProvider cellProvider)
        : rows_(
              std::make_shared<Rows>(
                  tableView,
                  [provider = std::move(cellProvider)](
                      CollectionView &view, const IndexPath &indexPath, const ItemIdentifier &item
                  ) { return provider(static_cast<TableView &>(view), indexPath, item); }
              )
          ) {}

    void
    apply(const Snapshot &snapshot, bool animatingDifferences = true, std::function<void()> completion = {}) {
        rows_->apply(snapshot, animatingDifferences, std::move(completion));
    }

    void applySnapshotUsingReloadData(const Snapshot &snapshot, std::function<void()> completion = {}) {
        rows_->applySnapshotUsingReloadData(snapshot, std::move(completion));
    }

    Snapshot snapshot() const {
        return rows_->snapshot();
    }

    std::optional<ItemIdentifier> itemIdentifierForIndexPath(const IndexPath &indexPath) const {
        return rows_->itemIdentifierForIndexPath(indexPath);
    }

    std::optional<IndexPath> indexPathForItemIdentifier(const ItemIdentifier &item) const {
        return rows_->indexPathForItemIdentifier(item);
    }

    std::optional<SectionIdentifier> sectionIdentifierForIndex(size_t index) const {
        return rows_->sectionIdentifierForIndex(index);
    }

    // Without canReorderItem, no row can move.
    void setReorderingHandlers(typename Rows::ReorderingHandlers handlers) {
        rows_->setReorderingHandlers(std::move(handlers));
    }

    size_t numberOfSections(TableView &tableView) override {
        return rows_->numberOfSections(tableView);
    }

    size_t numberOfRowsInSection(TableView &tableView, size_t section) override {
        return rows_->numberOfItemsInSection(tableView, section);
    }

    std::shared_ptr<TableViewCell>
    cellForRowAtIndexPath(TableView &tableView, const IndexPath &indexPath) override {
        return std::static_pointer_cast<TableViewCell>(rows_->cellForItemAtIndexPath(tableView, indexPath));
    }

    bool canMoveRowAtIndexPath(TableView &tableView, const IndexPath &indexPath) override {
        return rows_->canMoveItemAtIndexPath(tableView, indexPath);
    }

    void moveRowAtIndexPath(TableView &tableView, const IndexPath &from, const IndexPath &to) override {
        rows_->moveItemAtIndexPath(tableView, from, to);
    }

    private:
    std::shared_ptr<Rows> rows_;
};
} // namespace morphglass
