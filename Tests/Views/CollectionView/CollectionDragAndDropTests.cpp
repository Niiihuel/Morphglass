//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Interactions/DragInteraction/DragInteraction.h"
#include "Morphglass/Interactions/DropInteraction/DropInteraction.h"
#include "Morphglass/Views/CollectionView/CollectionViewCell.h"
#include "Morphglass/Views/CollectionView/CollectionViewDragAndDrop.h"
#include "Morphglass/Views/CollectionViewFlowLayout/CollectionViewFlowLayout.h"
#include "Morphglass/Views/TableView/TableView.h"
#include "Morphglass/Views/TableView/TableViewCell.h"
#include <algorithm>
#include <iostream>
#include <map>
#include <numeric>
#include <optional>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

struct List final : TableViewDataSource, CollectionViewDragDelegate, CollectionViewDropDelegate {
    std::vector<int> rows = std::vector<int>(20);
    CollectionViewDropIntent intent = CollectionViewDropIntent::InsertAtDestinationIndexPath;
    bool reloads = false;
    int asked = 0;
    std::vector<std::string> ends;

    List() {
        std::iota(rows.begin(), rows.end(), 0);
    }

    size_t numberOfRowsInSection(TableView &, size_t) override {
        return rows.size();
    }

    std::shared_ptr<TableViewCell>
    cellForRowAtIndexPath(TableView &table, const IndexPath &indexPath) override {
        require(indexPath.item < rows.size(), "The data source is asked for a row that it does not have");
        auto cell = table.dequeueReusableCell("row", indexPath);
        ListContentConfiguration content;
        content.text = std::to_string(rows[indexPath.item]);
        cell->setContentConfiguration(std::make_shared<ListContentConfiguration>(content));
        return cell;
    }

    bool canMoveRowAtIndexPath(TableView &, const IndexPath &) override {
        return true;
    }

    void moveRowAtIndexPath(TableView &, const IndexPath &from, const IndexPath &to) override {
        const int row = rows[from.item];
        rows.erase(rows.begin() + static_cast<long>(from.item));
        rows.insert(rows.begin() + static_cast<long>(to.item), row);
    }

    std::vector<DragItem> itemsForBeginningDrag(CollectionView &, const IndexPath &indexPath) override {
        return {{.item = {.text = "Row"}, .localObject = rows[indexPath.item]}};
    }

    void dragSessionDidEnd(CollectionView &, DragSession &, DropOperation operation) override {
        ends.push_back("drag " + std::to_string(static_cast<int>(operation)));
    }

    CollectionViewDropProposal dropSessionDidUpdate(
        CollectionView &, const DragSession &session, const std::optional<IndexPath> &
    ) override {
        ++asked;
        return {session.allowsMoveOperation() ? DropOperation::Move : DropOperation::Copy, intent};
    }

    void performDrop(CollectionView &view, CollectionViewDropCoordinator &coordinator) override {
        const auto destination = coordinator.destinationIndexPath();
        if (!destination || intent == CollectionViewDropIntent::InsertIntoDestinationIndexPath) {
            ends.push_back("into " + (destination ? std::to_string(destination->item) : "nothing"));
            if (destination) {
                coordinator.dropItemIntoItemAtIndexPath(0, *destination, {10, 10, 24, 24});
            }
            return;
        }
        std::vector<IndexPath> removed;
        std::vector<int> values;
        for (const auto &item : coordinator.items()) {
            values.push_back(std::any_cast<int>(item.item.localObject));
            if (item.sourceIndexPath) {
                removed.push_back(*item.sourceIndexPath);
            }
        }
        const auto change = [&] {
            for (const int value : values) {
                std::erase(rows, value);
            }
            rows.insert(rows.begin() + static_cast<long>(destination->item), values.begin(), values.end());
        };
        if (reloads) {
            change();
            view.reloadData();
        } else {
            view.performBatchUpdates([&] {
                change();
                view.deleteItemsAtIndexPaths(removed);
                std::vector<IndexPath> inserted;
                for (size_t index = 0; index < values.size(); ++index) {
                    inserted.push_back({0, destination->item + index});
                }
                view.insertItemsAtIndexPaths(inserted);
            });
        }
        for (size_t index = 0; index < values.size(); ++index) {
            coordinator.dropItemToItemAtIndexPath(index, {0, destination->item + index});
        }
    }
};

// The largest radius of the corners of a view and what is in it.
double roundest(const View &view) {
    double radius = view.layer()->cornerRadii().topLeft;
    for (const auto &child : view.subviews()) {
        radius = std::max(radius, roundest(*child));
    }
    return radius;
}

std::shared_ptr<View> layerNamed(const std::shared_ptr<View> &view, const std::string &name) {
    if (view->layer()->name() == name) {
        return view;
    }
    for (const auto &child : view->subviews()) {
        if (const auto found = layerNamed(child, name)) {
            return found;
        }
    }
    return nullptr;
}

struct Fixture : ComponentScene {
    std::shared_ptr<List> list = std::make_shared<List>();
    std::shared_ptr<TableView> table = std::make_shared<TableView>(TableViewStyle::Plain);

    explicit Fixture(bool drops = true) : ComponentScene({400, 600}) {
        table->registerCell("row", [] { return std::make_shared<TableViewCell>(); });
        table->setRowHeight(50);
        table->setDataSource(list);
        table->setDragDelegate(list);
        if (drops) {
            table->setDropDelegate(list);
        }
        table->setFrame({0, 0, 400, 500});
        root->view()->addSubview(table);
        advance();
    }

    // With the pointer of a desktop, which drags at once.
    void onDesktop() {
        auto traits = scene->traitCollection();
        traits.userInterfaceIdiom = UserInterfaceIdiom::Mac;
        scene->setTraitCollection(traits);
        advance();
    }

    void point(PointerPhase phase, lightmorph::Point point) {
        PointerEvent event;
        event.phase = phase;
        event.kind = PointerKind::Mouse;
        event.identifier = 1;
        event.timestamp = time;
        event.location = point;
        sendTouch(scene, event);
        advance();
    }

    void pull(lightmorph::Point from, lightmorph::Point to) {
        point(PointerPhase::Began, from);
        for (int step = 1; step <= 10; ++step) {
            point(
                PointerPhase::Moved,
                {from.x + (to.x - from.x) * step / 10, from.y + (to.y - from.y) * step / 10}
            );
        }
    }

    // Where the line is, or nothing.
    std::optional<lightmorph::Rect> line() const {
        const auto marker = layerNamed(window, "DropMarker");
        if (!marker) {
            return std::nullopt;
        }
        const auto center = centerOf(marker);
        const auto size = marker->bounds().size;
        return lightmorph::Rect{
            center.x - size.width / 2, center.y - size.height / 2, size.width, size.height
        };
    }

    static lightmorph::Point row(double index) {
        return {200, index * 50 + 25};
    }

    void lift(double index) {
        send(PointerPhase::Began, row(index));
        advance(0.6);
    }

    void go(double from, double to) {
        for (int step = 1; step <= 10; ++step) {
            send(PointerPhase::Moved, row(from + (to - from) * step / 10));
            advance(0.03);
        }
        advance(0.5);
    }

    std::shared_ptr<TableViewCell> cellShowing(const std::string &text) const {
        for (const auto &cell : table->visibleCells()) {
            const auto content =
                std::dynamic_pointer_cast<const ListContentConfiguration>(cell->contentConfiguration());
            if (content && content->text == text) {
                return std::static_pointer_cast<TableViewCell>(cell);
            }
        }
        return nullptr;
    }

    double top(const std::string &text) const {
        const auto cell = cellShowing(text);
        return cell ? cell->center().y - cell->bounds().size.height / 2 - table->contentOffset().y : -1000;
    }
};

void movesWithinTheList(bool drops, bool reloads) {
    Fixture f(drops);
    f.list->reloads = reloads;
    f.lift(1);
    require(f.table->hasActiveDrag(), "A long press does not lift the row");
    f.go(1, 4);
    const auto preview = f.window->subviews().back();
    require(
        preview->layer()->name() == "DragPreview" && near(roundest(*preview), 25, 1),
        "The corners of the row are not round while it is dragged"
    );
    require(f.table->hasActiveDrop(), "The list does not take its own row");
    require(
        near(f.top("2"), 50, 1) && near(f.top("4"), 150, 1) && near(f.top("5"), 250, 1), "It opens no room"
    );
    require(f.cellShowing("1")->alpha() == 0, "The row is seen in its room");
    f.send(PointerPhase::Ended, Fixture::row(4));
    std::map<std::string, double> before;
    for (const char *row : {"0", "2", "3", "4", "5", "6"}) {
        before[row] = f.top(row);
    }
    for (int frame = 0; frame < 20; ++frame) {
        for (const auto &[row, place] : before) {
            require(
                near(f.top(row), place, 1),
                "The row " + row + " moves after the drop, from " + std::to_string(place) + " to " +
                    std::to_string(f.top(row)) +
                    (reloads ? ", reloading"
                     : drops ? ""
                             : ", on its own")
            );
        }
        f.advance(0.03);
    }
    f.advance(1);
    require(!preview->superview(), "Something of the row that was dragged stays");
    require(
        (std::vector(f.list->rows.begin(), f.list->rows.begin() + 6) == std::vector{0, 2, 3, 4, 1, 5}),
        "The data does not move"
    );
    require(near(f.top("1"), 200, 1) && f.cellShowing("1")->alpha() == 1, "The row does not arrive");
    require(
        f.list->ends == std::vector<std::string>{"drag 3"} && !f.table->hasActiveDrag(), "It does not end"
    );
}

void goesBack() {
    Fixture f;
    f.lift(1);
    f.go(1, 4);
    // Out of the list.
    f.send(PointerPhase::Moved, {200, 570});
    f.advance(0.6);
    require(
        !f.table->hasActiveDrop() && near(f.top("2"), 100, 1),
        "The room does not close: " + std::to_string(f.top("2"))
    );
    require(
        near(f.cellShowing("1")->alpha(), 0.5) && near(f.top("1"), 50, 1), "The row is not left in its place"
    );
    f.send(PointerPhase::Ended, {200, 570});
    f.advance(1);
    require(f.cellShowing("1")->alpha() == 1 && f.list->rows[1] == 1, "The row does not go back");
    require(f.list->ends == std::vector<std::string>{"drag 0"}, "It is dropped somewhere");
}

void scrollsAtTheEdge() {
    Fixture f;
    f.lift(2);
    f.go(2, 9.4);
    f.advance(1);
    for (int frame = 0; frame < 200; ++frame) {
        f.advance(1.0 / 60);
    }
    require(near(f.table->contentOffset().y, 500, 1), "It does not scroll to the end");
    // The row it came from is far away, and what is lifted is still seen.
    require(!f.cellShowing("3"), "The rows that are gone are still there");
    f.send(PointerPhase::Ended, Fixture::row(9.4));
    f.advance(1.5);
    require(f.list->rows.back() == 2 && near(f.top("2"), 450, 1), "It does not go to the end");
    require(f.cellShowing("2")->alpha() == 1, "It is not seen at the end");
}

void takesFromElsewhere() {
    Fixture f;

    struct Source final : DragInteractionDelegate {
        std::vector<DragItem> itemsForBeginningDrag(DragInteraction &, lightmorph::Point) override {
            return {{.item = {}, .localObject = 77}};
        }

        bool allowsMoveOperation(DragInteraction &) override {
            return false;
        }
    };

    const auto source = std::make_shared<Source>();
    const auto chip = std::make_shared<View>();
    chip->setFrame({180, 530, 40, 40});
    chip->addInteraction(std::make_shared<DragInteraction>(source));
    f.root->view()->addSubview(chip);
    f.advance();
    f.send(PointerPhase::Began, {200, 550});
    f.advance(0.6);
    f.send(PointerPhase::Moved, {200, 440});
    f.advance(0.05);
    f.send(PointerPhase::Moved, Fixture::row(3));
    f.advance(0.6);
    require(near(f.top("2"), 100, 1) && near(f.top("3"), 200, 1), "There is no room for the new one");
    require(f.table->visibleCells().size() >= 10, "The cells are gone");
    f.send(PointerPhase::Moved, Fixture::row(5));
    f.advance(0.6);
    require(near(f.top("3"), 150, 1) && near(f.top("5"), 300, 1), "The room does not move");
    f.send(PointerPhase::Ended, Fixture::row(5));
    f.advance(0.05);
    require(near(f.top("3"), 150, 1) && near(f.top("5"), 300, 1), "The rows move after the drop");
    f.advance(1);
    require(f.list->rows[5] == 77 && f.list->rows.size() == 21, "The new one is not in the data");
    require(near(f.top("77"), 250, 1) && f.cellShowing("77")->alpha() == 1, "The new one is not seen");

    // Room that is not used closes.
    f.send(PointerPhase::Began, {200, 550});
    f.advance(0.6);
    f.send(PointerPhase::Moved, {200, 440});
    f.advance(0.05);
    f.send(PointerPhase::Moved, Fixture::row(1));
    f.advance(0.6);
    require(near(f.top("1"), 100, 1), "There is no room the second time");
    f.send(PointerPhase::Cancelled, Fixture::row(1));
    f.advance(1);
    require(near(f.top("1"), 50, 1) && f.list->rows.size() == 21, "The room does not close");
}

void goesIntoARow() {
    Fixture f;
    f.list->intent = CollectionViewDropIntent::InsertIntoDestinationIndexPath;
    f.lift(1);
    f.go(1, 4);
    require(near(f.top("4"), 200, 1), "It opens room to go into a row");
    require(
        f.cellShowing("4")->configurationState().cellDropState == CellDropState::Targeted &&
            f.cellShowing("5")->configurationState().cellDropState == CellDropState::NotTargeted,
        "The row does not know that it is the one"
    );
    f.send(PointerPhase::Ended, Fixture::row(4));
    f.advance(1);
    require(f.list->ends == std::vector<std::string>{"into 4", "drag 3"}, "It goes into another");
    require(
        f.cellShowing("4")->configurationState().cellDropState == CellDropState::None, "The row still waits"
    );
}

void movesTheSelected() {
    Fixture f;
    f.table->setAllowsMultipleSelection(true);
    for (const size_t row : {2, 5}) {
        f.table->selectItemAtIndexPath(IndexPath{0, row}, false, CollectionViewScrollPosition::None);
    }
    f.lift(2);
    f.go(2, 8);
    f.send(PointerPhase::Ended, Fixture::row(8));
    f.advance(1.2);
    const auto &rows = f.list->rows;
    const auto first = std::ranges::find(rows, 2) - rows.begin();
    require(
        rows.size() == 20 && rows[static_cast<size_t>(first) + 1] == 5 && first > 5, "They do not go together"
    );
    for (const auto &cell : f.table->visibleCells()) {
        require(cell->alpha() == 1, "A cell is not seen at the end");
    }
}

// Rows stay where they are on the desktop, and a line says where what is dragged goes.
void marksThePlaceOnTheDesktop(bool drops) {
    Fixture f(drops);
    f.onDesktop();
    f.pull(Fixture::row(1), Fixture::row(4.3));
    require(f.table->hasActiveDrag() && f.table->hasActiveDrop(), "The pointer does not drag the row");
    auto line = f.line();
    require(line.has_value(), "No line marks the place");
    require(
        near(line->origin.y, 249) && near(line->size.height, 2) && near(line->size.width, 400),
        "The line is not between the rows"
    );
    require(near(f.top("2"), 100) && near(f.top("5"), 250), "The rows make room");
    require(f.cellShowing("1")->alpha() == 1, "The row that is dragged is not left as it was");
    const auto preview = f.window->subviews().back();
    require(preview->layer()->name() == "DragPreview", "Nothing is dragged");
    require(
        roundest(*preview) == 0 && preview->subviews().front()->alpha() == 1 &&
            preview->subviews().front()->transform() == lightmorph::Transform3D(),
        "A row grows or is seen through"
    );
    // At once, on the other half of the row.
    f.point(PointerPhase::Moved, Fixture::row(3.7));
    line = f.line();
    require(line && near(line->origin.y, 199), "The line does not follow the pointer");
    f.point(PointerPhase::Ended, Fixture::row(3.7));
    require(!f.line(), "The line stays after the drop");
    f.advance(1.2);
    require(
        std::vector(f.list->rows.begin(), f.list->rows.begin() + 5) == std::vector{0, 2, 3, 1, 4},
        "The row goes to another place"
    );
    require(near(f.top("1"), 150) && near(f.top("4"), 200), "The rows are not in their places");
    require(!preview->superview() && f.cellShowing("1")->contentView()->alpha() == 1, "Something stays");

    // Up, and out of the list.
    f.pull(Fixture::row(5), Fixture::row(1.8));
    line = f.line();
    require(line && near(line->origin.y, 49 + 50), "The line is not over the row");
    f.point(PointerPhase::Moved, {200, 570});
    require(!f.line(), "The line stays when the drag leaves");
    f.point(PointerPhase::Ended, {200, 570});
    f.advance(1);
    require(f.list->rows[5] == 5 && !f.table->hasActiveDrag(), "It does not go back");
}

// What is dragged turns into what the view that would take it says, after a moment.
void changesOverAnotherOnTheDesktop() {
    struct Tiles final : DropInteractionDelegate {
        std::shared_ptr<View> tile;

        std::shared_ptr<View>
        viewForDraggedItem(DropInteraction &, const DragItem &, const DragSession &) override {
            tile = std::make_shared<View>();
            tile->setBounds({0, 0, 60, 60});
            tile->setBackgroundColor(Color::systemRed());
            return tile;
        }

        void performDrop(DropInteraction &, const DragSession &) override {}
    };

    Fixture f;
    f.onDesktop();
    const auto tiles = std::make_shared<Tiles>();
    const auto well = std::make_shared<View>();
    well->setFrame({0, 500, 400, 100});
    well->addInteraction(std::make_shared<DropInteraction>(tiles));
    f.root->view()->addSubview(well);
    f.pull({300, 75}, {300, 550});
    f.advance(0.3);
    require(!tiles->tile, "It changes at once");
    f.advance(0.8);
    require(tiles->tile && tiles->tile->window(), "It does not change");
    // The pointer is on the same part of it: three quarters of its width.
    const auto center = f.centerOf(tiles->tile);
    require(near(center.x, 285, 0.5) && near(center.y, 550, 0.5), "It is not under the pointer");
    const auto platter = tiles->tile->superview()->superview();
    require(near(platter->alpha(), 0.9) && near(platter->bounds().size.width, 60), "It is not a copy");
    const auto badge = layerNamed(f.window, "DragBadge");
    require(badge && near(f.centerOf(badge).x, center.x + 26, 0.5), "The badge is not at its corner");
    f.point(PointerPhase::Moved, {300, 400});
    f.advance(0.6);
    require(!tiles->tile->window() && near(platter->bounds().size.width, 400), "It does not change back");
    f.point(PointerPhase::Moved, {300, 590});
    f.point(PointerPhase::Ended, {300, 590});
    f.advance(1);
    require(!platter->window(), "Something stays");

    // One movement as long as several rows takes the one that was under the pointer.
    f.point(PointerPhase::Began, Fixture::row(2));
    f.point(PointerPhase::Moved, Fixture::row(6));
    f.point(PointerPhase::Moved, Fixture::row(6.2));
    f.point(PointerPhase::Ended, Fixture::row(6.2));
    f.advance(1);
    require(f.list->rows[6] == 2, "It takes another row");
}

// A grid whose delegate has a size for each item.
struct Grid final : CollectionViewDataSource, CollectionViewDelegateFlowLayout, CollectionViewDropDelegate {
    size_t count = 0;

    size_t numberOfItemsInSection(CollectionView &, size_t) override {
        return count;
    }

    std::shared_ptr<CollectionViewCell>
    cellForItemAtIndexPath(CollectionView &view, const IndexPath &indexPath) override {
        require(indexPath.item < count, "The grid is asked for a cell that it does not have");
        return view.dequeueReusableCell("item", indexPath);
    }

    std::optional<lightmorph::Size>
    sizeForItemAtIndexPath(CollectionView &, CollectionViewLayout &, const IndexPath &indexPath) override {
        require(indexPath.item < count, "The grid is asked for a size that it does not have");
        return lightmorph::Size{90, 60 + 20 * static_cast<double>(indexPath.item % 2)};
    }

    CollectionViewDropProposal
    dropSessionDidUpdate(CollectionView &, const DragSession &, const std::optional<IndexPath> &) override {
        return {DropOperation::Copy, CollectionViewDropIntent::InsertAtDestinationIndexPath};
    }

    void performDrop(CollectionView &view, CollectionViewDropCoordinator &coordinator) override {
        ++count;
        view.insertItemsAtIndexPaths({*coordinator.destinationIndexPath()});
        coordinator.dropItemToItemAtIndexPath(0, *coordinator.destinationIndexPath());
    }
};

void fillsAGrid() {
    ComponentScene f({400, 600});
    const auto grid = std::make_shared<Grid>();
    const auto view = std::make_shared<CollectionView>(std::make_shared<CollectionViewFlowLayout>());
    view->registerCell("item", [] { return std::make_shared<CollectionViewCell>(); });
    view->setDataSource(grid);
    view->setDelegate(grid);
    view->setDropDelegate(grid);
    view->setFrame({0, 0, 400, 500});
    f.root->view()->addSubview(view);
    f.advance();
    for (size_t round = 1; round <= 5; ++round) {
        const std::vector<DragItem> items{{.item = {.text = "New"}}};
        f.scene->dispatchDrag({60, 40}, items);
        f.advance(0.4);
        f.scene->dispatchDrop({60, 40}, items);
        f.advance(1);
        require(grid->count == round, "The grid does not take it");
    }
    require(view->visibleCells().size() == 5, "The grid does not show them");
}
} // namespace

int main() {
    try {
        movesWithinTheList(true, false);
        movesWithinTheList(false, false);
        movesWithinTheList(true, true);
        goesBack();
        scrollsAtTheEdge();
        takesFromElsewhere();
        goesIntoARow();
        movesTheSelected();
        fillsAGrid();
        marksThePlaceOnTheDesktop(true);
        marksThePlaceOnTheDesktop(false);
        changesOverAnotherOnTheDesktop();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
