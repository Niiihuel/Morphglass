//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Controllers/TableViewController/TableViewController.h"
#include <stdexcept>

namespace morphglass {
void TableViewController::loadView() {
    auto table = std::make_shared<TableView>(style_);
    const auto self = std::static_pointer_cast<TableViewController>(shared_from_this());
    table->setDataSource(self);
    table->setDelegate(self);
    setView(std::move(table));
}

void TableViewController::viewWillAppear(bool animated) {
    ViewController::viewWillAppear(animated);
    const auto table = clearsSelectionOnViewWillAppear_ ? tableView() : nullptr;
    if (!table) {
        return;
    }
    for (const auto &indexPath : table->indexPathsForSelectedRows()) {
        table->deselectRowAtIndexPath(indexPath, animated);
    }
}

void TableViewController::viewDidAppear(bool animated) {
    ViewController::viewDidAppear(animated);
    if (const auto table = tableView()) {
        table->flashScrollIndicators();
    }
}

void TableViewController::setEditing(bool editing, bool animated) {
    ViewController::setEditing(editing, animated);
    if (isViewLoaded()) {
        tableView()->setEditing(editing, animated);
    }
}

size_t TableViewController::numberOfRowsInSection(TableView &, size_t) {
    return 0;
}

std::shared_ptr<TableViewCell> TableViewController::cellForRowAtIndexPath(TableView &, const IndexPath &) {
    throw std::logic_error("TableViewController has rows but does not provide their cells");
}
} // namespace morphglass
