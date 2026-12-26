//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Views/TableView/TableView.h"

namespace morphglass {
// A view controller whose view is a table view, with the controller as its data source and delegate.
// Subclasses override the methods they need.
class TableViewController : public ViewController, public TableViewDataSource, public TableViewDelegate {
    public:
    explicit TableViewController(TableViewStyle style = TableViewStyle::Plain) : style_(style) {}

    // Loads the view if needed.
    std::shared_ptr<TableView> tableView() {
        return std::dynamic_pointer_cast<TableView>(view());
    }

    // Whether viewWillAppear deselects the selected rows (true by default).
    bool clearsSelectionOnViewWillAppear() const {
        return clearsSelectionOnViewWillAppear_;
    }

    void setClearsSelectionOnViewWillAppear(bool clears) {
        clearsSelectionOnViewWillAppear_ = clears;
    }

    void setEditing(bool editing, bool animated = false) override;

    // No rows by default; subclasses provide their content.
    size_t numberOfRowsInSection(TableView &tableView, size_t section) override;

    std::shared_ptr<TableViewCell>
    cellForRowAtIndexPath(TableView &tableView, const IndexPath &indexPath) override;

    protected:
    void loadView() override;

    void viewWillAppear(bool animated) override;

    // Flashes the scroll indicators.
    void viewDidAppear(bool animated) override;

    private:
    TableViewStyle style_;
    bool clearsSelectionOnViewWillAppear_ = true;
};
} // namespace morphglass
