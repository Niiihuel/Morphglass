//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "UiUi/Controllers/InspectorController/InspectorController.h"
#include "UiUi/Views/Table/Table.h"
#include "UiUi/Views/TableView/TableView.h"
#include <algorithm>
#include <iostream>

namespace {
using namespace uiui;
using namespace uiui::testing;

void sortsRows() {
    ComponentScene f({900, 700});
    std::vector<std::pair<std::string, int>> peaks{{"Lanín", 3776}, {"Aconcagua", 6961}, {"Fitz Roy", 3405}};
    const auto table = Table::create(
        {{.title = "Name", .value = [&](size_t row) { return peaks[row].first; }, .isSortable = true},
         {.title = "Height",
          .value = [&](size_t row) { return std::to_string(peaks[row].second); },
          .width = 120,
          .alignment = TextAlignment::Right,
          .isSortable = true},
         {.title = "Notes", .value = [](size_t) { return "None"; }}},
        peaks.size()
    );
    TraitCollection regular;
    regular.horizontalSizeClass = UserInterfaceSizeClass::Regular;
    f.root->setTraitOverrides(regular);
    table->setFrame({0, 0, 900, 700});
    f.root->view()->addSubview(table);
    std::vector<TableSort> sorts;
    table->setSortHandler([&](const TableSort &sort) {
        sorts.push_back(sort);
        std::ranges::sort(peaks, [&](const auto &a, const auto &b) {
            const bool before = sort.column == 0 ? a.first < b.first : a.second < b.second;
            return before == sort.isAscending;
        });
    });
    int selections = 0;
    table->setSelectionHandler([&] { ++selections; });
    f.advance(0.1);
    const auto frames = table->columnFrames();
    require(frames.size() == 3 && near(frames[1].size.width, 120), "A column takes its width");
    require(near(frames[0].size.width, frames[2].size.width), "And the others share the rest");
    f.tap({frames[0].origin.x + 10, 16});
    require(sorts.size() == 1 && peaks[0].first == "Aconcagua", "A title sorts by its column");
    f.tap({frames[0].origin.x + 10, 16});
    require(sorts.size() == 2 && !sorts[1].isAscending && peaks[0].first == "Lanín", "And turns it around");
    f.tap({frames[2].origin.x + 10, 16});
    require(sorts.size() == 2, "Unless it does not sort");
    f.advance(0.2);
    f.tap(f.centerOf(table->tableView()->cellForRowAtIndexPath({0, 1})));
    require(table->selectedRows() == std::vector<size_t>{1} && selections == 1, "A row is selected");
    regular.horizontalSizeClass = UserInterfaceSizeClass::Compact;
    f.root->setTraitOverrides(regular);
    f.advance(0.1);
    require(table->columnFrames().size() == 1, "A compact width shows the first column");
}

void inspects() {
    ComponentScene f({900, 700});
    const auto content = std::make_shared<ViewController>();
    const auto details = std::make_shared<ViewController>();
    const auto inspector = std::make_shared<InspectorController>(content, details);
    std::vector<bool> changes;
    inspector->setInspectorPresentedChanged([&](bool presented) { changes.push_back(presented); });
    TraitCollection traits;
    traits.horizontalSizeClass = UserInterfaceSizeClass::Regular;
    inspector->setTraitOverrides(traits);
    f.window->setRootViewController(inspector);
    f.advance(0.1);
    require(near(content->view()->bounds().size.width, 900), "The content takes all the width");
    inspector->setInspectorPresented(true);
    f.advance(0.1);
    const double moving = content->view()->bounds().size.width;
    require(moving < 900 && moving > 630, "The column slides in");
    f.advance(2);
    require(near(content->view()->bounds().size.width, 630), "Beside the content");
    require(near(f.centerOf(details->view()).x, 900 - 135, 1), "At its trailing edge");
    traits.horizontalSizeClass = UserInterfaceSizeClass::Compact;
    inspector->setTraitOverrides(traits);
    f.advance(2);
    require(near(content->view()->bounds().size.width, 900), "Without room beside it");
    require(inspector->presentedViewController() != nullptr, "It goes in a sheet");
    require(
        details->view()->window() != nullptr && inspector->isInspectorPresented(), "With the same details"
    );
    inspector->dismiss(true);
    f.advance(2);
    require(
        !inspector->isInspectorPresented() && changes == std::vector<bool>{true, false}, "Closing it tells so"
    );
}
} // namespace

int main() {
    try {
        sortsRows();
        inspects();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
