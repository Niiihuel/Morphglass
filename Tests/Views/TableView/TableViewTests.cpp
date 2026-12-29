//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/CollectionViewList/Internal/ListBackgroundView.h"
#include "Source/Views/CollectionViewList/Internal/ListSeparatorView.h"
#include "Tests/Support/ComponentScene.h"
#include "Tests/Support/ScrollInput.h"
#include "Tests/Support/TestMediaPlayer.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Controllers/TableViewController/TableViewController.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/TableView/TableViewDiffableDataSource.h"
#include <algorithm>
#include <cmath>
#include <iostream>

using namespace morphglass;
using namespace morphglass::testing;

namespace {
struct Fruits final : TableViewController {
    using TableViewController::TableViewController;

    std::vector<std::vector<std::string>> rows{{"Apple", "Banana", "Cherry"}, {"Date", "Elderberry"}};
    std::vector<std::string> headers{"First", ""};
    std::vector<std::string> index;
    std::string detail;
    bool pictures = false;
    std::vector<IndexPath> selected;
    std::vector<IndexPath> details;
    std::vector<IndexPath> inserted;
    int scrolls = 0;
    std::optional<double> firstHeight;
    TableViewCellAccessoryType accessory = TableViewCellAccessoryType::None;
    TableViewCellEditingStyle style = TableViewCellEditingStyle::Delete;

    void viewDidLoad() override {
        TableViewController::viewDidLoad();
        tableView()->registerCell("cell", [] {
            return std::make_shared<TableViewCell>(TableViewCellStyle::Value1);
        });
    }

    size_t numberOfSections(TableView &) override {
        return rows.size();
    }

    size_t numberOfRowsInSection(TableView &, size_t section) override {
        return rows[section].size();
    }

    std::shared_ptr<TableViewCell>
    cellForRowAtIndexPath(TableView &table, const IndexPath &indexPath) override {
        const auto cell = table.dequeueReusableCell("cell", indexPath);
        auto content = cell->defaultContentConfiguration();
        content.text = rows[indexPath.section][indexPath.item];
        content.secondaryText = detail;
        if (pictures && indexPath.item % 2 == 1) {
            content.image = Image::systemNamed("star");
        }
        cell->setContentConfiguration(std::make_shared<ListContentConfiguration>(content));
        cell->setAccessoryType(accessory);
        return cell;
    }

    std::string titleForHeaderInSection(TableView &, size_t section) override {
        return section < headers.size() ? headers[section] : std::string();
    }

    std::vector<std::string> sectionIndexTitles(TableView &) override {
        return index;
    }

    std::optional<double> heightForRowAtIndexPath(TableView &, const IndexPath &indexPath) override {
        return indexPath == IndexPath{0, 0} ? firstHeight : std::nullopt;
    }

    void didSelectRowAtIndexPath(TableView &, const IndexPath &indexPath) override {
        selected.push_back(indexPath);
    }

    void accessoryButtonTappedForRowWithIndexPath(TableView &, const IndexPath &indexPath) override {
        details.push_back(indexPath);
    }

    TableViewCellEditingStyle editingStyleForRowAtIndexPath(TableView &, const IndexPath &) override {
        return style;
    }

    bool canEditRowAtIndexPath(TableView &, const IndexPath &indexPath) override {
        return indexPath.section == 0;
    }

    std::optional<SwipeActionsConfiguration>
    leadingSwipeActionsConfigurationForRowAtIndexPath(TableView &, const IndexPath &) override {
        return SwipeActionsConfiguration{{std::make_shared<ContextualAction>(
            ContextualActionStyle::Normal, "Pin", [](auto &, auto &, auto done) { done(true); }
        )}};
    }

    void commitEditingStyle(
        TableView &table, TableViewCellEditingStyle committed, const IndexPath &indexPath
    ) override {
        if (committed == TableViewCellEditingStyle::Insert) {
            inserted.push_back(indexPath);
            return;
        }
        rows[indexPath.section].erase(rows[indexPath.section].begin() + indexPath.item);
        table.deleteRowsAtIndexPaths({indexPath}, TableViewRowAnimation::Left);
    }

    bool canMoveRowAtIndexPath(TableView &, const IndexPath &) override {
        return true;
    }

    void moveRowAtIndexPath(TableView &, const IndexPath &from, const IndexPath &to) override {
        auto row = rows[from.section][from.item];
        rows[from.section].erase(rows[from.section].begin() + from.item);
        rows[to.section].insert(rows[to.section].begin() + to.item, std::move(row));
    }

    void scrollViewDidScroll(ScrollView &) override {
        ++scrolls;
    }
};

struct Stage : ComponentScene {
    std::shared_ptr<Fruits> fruits;

    explicit Stage(TableViewStyle style = TableViewStyle::Plain, std::function<void(Fruits &)> setUp = {}) {
        fruits = std::make_shared<Fruits>(style);
        if (setUp) {
            setUp(*fruits);
        }
        window->setRootViewController(fruits);
        advance(0.1);
    }

    std::shared_ptr<TableView> table() const {
        return fruits->tableView();
    }

    std::shared_ptr<TableViewCell> cell(size_t section, size_t row) const {
        const auto found = table()->cellForRowAtIndexPath({section, row});
        require(found != nullptr, "The row is displayed");
        return found;
    }

    lightmorph::Rect frame(const std::shared_ptr<View> &view) const {
        const auto center = centerOf(view);
        const auto size = view->bounds().size;
        return {center.x - size.width / 2, center.y - size.height / 2, size.width, size.height};
    }

    // A point of the row, from its leading edge when positive and from its trailing edge when negative.
    lightmorph::Point at(size_t section, size_t row, double x) const {
        const auto rect = frame(cell(section, row));
        return {
            x < 0 ? rect.origin.x + rect.size.width + x : rect.origin.x + x,
            rect.origin.y + rect.size.height / 2
        };
    }
};

std::shared_ptr<Label> labelWithText(const std::shared_ptr<View> &view, const std::string &text) {
    if (const auto label = std::dynamic_pointer_cast<Label>(view); label && label->text() == text) {
        return label;
    }
    for (const auto &child : view->subviews()) {
        if (const auto found = labelWithText(child, text)) {
            return found;
        }
    }
    return nullptr;
}

void showsSections() {
    Stage stage;
    require(stage.table()->numberOfRowsInSection(0) == 3, "It asks for the rows");
    require(labelWithText(stage.cell(0, 1), "Banana") != nullptr, "And shows them");
    require(labelWithText(stage.table(), "First") != nullptr, "A titled section has a header");
    const auto last = stage.frame(stage.cell(0, 2));
    const auto next = stage.frame(stage.cell(1, 0));
    require(near(last.origin.y + last.size.height, next.origin.y, 1), "One without a title has none");
    require(near(last.size.width, 400), "Rows of a plain table take its width");

    Stage inset(TableViewStyle::InsetGrouped);
    require(inset.frame(inset.cell(0, 0)).origin.x >= 16, "Rows of an inset one leave a margin");
}

void separatesRowsOnce() {
    for (const auto style : {TableViewStyle::Plain, TableViewStyle::Grouped, TableViewStyle::InsetGrouped}) {
        Stage stage(style);
        stage.advance(1);
        std::vector<double> lines;
        for (const auto &view : stage.table()->subviews()) {
            const auto line = std::dynamic_pointer_cast<detail::list::ListSeparatorView>(view);
            if (line && !line->isHidden() && line->alpha() > 0) {
                lines.push_back(line->center().y);
            }
        }
        std::ranges::sort(lines);
        require(lines.size() >= 2, "Lines between the rows");
        require(std::ranges::adjacent_find(lines) == lines.end(), "Two lines are at the same place");
    }
}

void selectsRows() {
    Stage stage;
    stage.tap(stage.at(0, 1, 100));
    require(stage.fruits->selected == std::vector<IndexPath>{{0, 1}}, "A tap selects the row");
    require(stage.table()->indexPathForSelectedRow() == IndexPath{0, 1}, "The table knows which");
    stage.table()->deselectRowAtIndexPath({0, 1}, true);
    stage.advance(1);
    require(!stage.table()->indexPathForSelectedRow(), "Until it is deselected");
}

void tapsDetails() {
    Stage stage(TableViewStyle::Plain, [](Fruits &fruits) {
        fruits.accessory = TableViewCellAccessoryType::DetailDisclosureButton;
    });
    bool tapped = false;
    for (double x = -80; x < -10 && !tapped; x += 8) {
        stage.fruits->details.clear();
        stage.tap(stage.at(0, 1, x));
        tapped = !stage.fruits->details.empty();
    }
    require(stage.fruits->details == std::vector<IndexPath>{{0, 1}}, "The detail button names its row");
}

void sizesRows() {
    Stage stage(TableViewStyle::Plain, [](Fruits &fruits) { fruits.firstHeight = 90; });
    require(near(stage.frame(stage.cell(0, 0)).size.height, 90), "The delegate gives a row's height");
    stage.table()->setRowHeight(60);
    stage.advance(0.1);
    require(near(stage.frame(stage.cell(0, 1)).size.height, 60), "The table gives the others'");
    auto header = std::make_shared<View>();
    header->setFrame({0, 0, 100, 120});
    stage.table()->setTableHeaderView(header);
    stage.advance(0.1);
    require(near(header->bounds().size.width, 400) && near(header->bounds().size.height, 120), "A header");
    require(stage.frame(header).origin.y < stage.frame(stage.cell(0, 0)).origin.y, "Is above the rows");
}

// The rows that come in do not solve the others again: their place is known from the first layout.
void knowsTheHeightOfEveryRow() {
    constexpr size_t count = 5000;
    Stage stage(TableViewStyle::Plain, [](Fruits &fruits) {
        fruits.rows = {std::vector<std::string>(count, "Fig")};
        fruits.headers.clear();
        fruits.pictures = true;
    });
    const auto table = stage.table();
    table->setRowHeight(44);
    stage.advance(0.1);
    require(near(table->contentSize().height, 44.0 * count), "Another height before the rows are seen");
    for (int page = 1; page <= 20; ++page) {
        table->setContentOffset({0, 330.0 * page}, false);
        stage.advance();
        require(near(table->contentSize().height, 44.0 * count), "It changes as they are");
    }
    const auto rows = table->indexPathsForVisibleRows();
    require(!rows.empty() && rows.front().item > 100, "It scrolls");
    // Those with an image have their text, and the line below it, further in.
    for (const auto &row : rows) {
        const auto cell = stage.frame(stage.cell(0, row.item));
        if (cell.origin.y + cell.size.height > stage.window->bounds().size.height) {
            continue;
        }
        const double text = stage.frame(labelWithText(stage.cell(0, row.item), "Fig")).origin.x;
        require((text > 40) == (row.item % 2 == 1), "The text is elsewhere");
        const auto lines = table->subviews();
        const auto line = std::ranges::find_if(lines, [&](const auto &view) {
            return std::dynamic_pointer_cast<detail::list::ListSeparatorView>(view) && view->alpha() > 0 &&
                   near(stage.centerOf(view).y, cell.origin.y + cell.size.height, 1);
        });
        require(line != lines.end(), "A new row has no line");
        require(
            near(stage.frame(*line).origin.x, std::max(text, 20.0), 0.5), "It does not begin at the text"
        );
    }
}

void deletesWithTheMinus() {
    Stage stage;
    const double text = stage.frame(labelWithText(stage.cell(0, 1), "Banana")).origin.x;
    stage.fruits->setEditing(true, true);
    stage.advance(0.05);
    const double moving = stage.frame(labelWithText(stage.cell(0, 1), "Banana")).origin.x;
    stage.advance(1);
    const double moved = stage.frame(labelWithText(stage.cell(0, 1), "Banana")).origin.x;
    require(moving >= text && moved > text + 20, "The text makes room for the controls");
    require(
        near(stage.frame(labelWithText(stage.cell(1, 0), "Date")).origin.x, text, 1),
        "In the rows that can be edited"
    );
    stage.tap(stage.at(0, 1, 28));
    stage.advance(1);
    require(stage.fruits->rows[0].size() == 3, "The minus asks first");
    require(labelWithText(stage.table(), "Delete") != nullptr, "By showing the button");
    stage.tap({360, stage.at(0, 1, 0).y});
    stage.advance(1.5);
    require(stage.fruits->rows[0] == std::vector<std::string>{"Apple", "Cherry"}, "Which deletes the row");
    require(labelWithText(stage.cell(0, 1), "Cherry") != nullptr, "And the next takes its place");
    stage.fruits->setEditing(false, false);
    stage.advance(0.1);
    require(
        near(stage.frame(labelWithText(stage.cell(0, 1), "Cherry")).origin.x, text, 1), "The text returns"
    );
}

void movesTheContentOnce() {
    Stage stage(TableViewStyle::Plain, [](Fruits &fruits) {
        fruits.detail = "12";
        fruits.accessory = TableViewCellAccessoryType::DisclosureIndicator;
    });
    const auto x = [&] { return stage.frame(labelWithText(stage.cell(0, 1), "12")).origin.x; };
    double previous = x();
    stage.fruits->setEditing(true, true);
    for (int frame = 0; frame < 60; ++frame) {
        stage.advance();
        require(x() <= previous + 0.5, "The value only moves towards its place");
        previous = x();
    }
    require(near(stage.centerOf(labelWithText(stage.cell(0, 1), "12")).y, stage.at(0, 1, 0).y, 1), "Inline");
}

void inserts() {
    Stage stage(TableViewStyle::Plain, [](Fruits &fruits) {
        fruits.style = TableViewCellEditingStyle::Insert;
    });
    stage.fruits->setEditing(true);
    stage.advance(0.1);
    stage.tap(stage.at(0, 2, 28));
    require(stage.fruits->inserted == std::vector<IndexPath>{{0, 2}}, "The plus inserts at once");
}

void swipesAndGoesBack() {
    Stage stage;
    const auto cell = stage.cell(0, 0);
    const double rest = cell->center().x;
    stage.drag(stage.at(0, 0, 380), stage.at(0, 0, 280));
    stage.advance(1);
    require(cell->configurationState().isSwiped, "The row does not stay open");
    const double open = cell->center().x;
    stage.tap({200, 700});
    stage.advance(0.05);
    require(!cell->configurationState().isSwiped, "The row looks swiped until it rests");
    require(cell->center().x > open && cell->center().x < rest - 5, "It jumps back");
    stage.advance(1.5);
    require(near(cell->center().x, rest, 1), "It does not go back");
    const auto table = stage.table();
    stage.drag(stage.at(0, 0, 380), stage.at(0, 0, 280));
    stage.advance(1);
    table->setEditing(false, true);
    stage.advance(0.05);
    require(cell->center().x > open && cell->center().x < rest - 5, "Leaving editing slides it back");
    stage.advance(0.9);
    require(near(cell->center().x, rest, 0.5) && !cell->configurationState().isSwiped, "To its place");
    stage.drag(stage.at(0, 0, 80), stage.at(0, 0, 180));
    stage.advance(1);
    require(
        cell->configurationState().isSwiped && cell->center().x > rest + 40, "The other way, the leading ones"
    );
}

void swipesToDelete() {
    Stage stage;
    stage.drag(stage.at(0, 0, 380), stage.at(0, 0, 10));
    stage.advance(1.5);
    require(stage.fruits->rows[0].size() == 2, "A full swipe deletes");
    stage.drag(stage.at(1, 0, 380), stage.at(1, 0, 10));
    stage.advance(1.5);
    require(stage.fruits->rows[1].size() == 2, "Not a row that cannot be edited");
}

void scrollsWithTheWheel() {
    ComponentScene f;
    const auto table = std::make_shared<Fruits>();
    table->rows = {std::vector<std::string>(60, "Fruit")};
    f.window->setRootViewController(table);
    f.advance();
    const auto &view = table->tableView();
    const double start = view->contentOffset().y;
    const auto turn = [&](InputPhase phase, double delta) {
        f.scene->dispatchScroll(wheelScroll({200, 300}, {0, delta}, f.time, phase));
        f.advance(0.05);
    };
    turn(InputPhase::Began, -40);
    turn(InputPhase::Changed, -40);
    require(view->contentOffset().y > start + 20, "The rows follow the wheel as it turns");
    turn(InputPhase::Ended, 0);
}

void movesRows() {
    Stage stage;
    const auto from = stage.at(0, 0, -24);
    const auto to = stage.at(0, 2, -24);
    stage.drag(from, {to.x, to.y + 10});
    stage.advance(1);
    require(stage.fruits->rows[0][0] == "Apple", "Rows move only while editing");
    stage.table()->setContentOffset({0, stage.table()->contentOffset().y});
    stage.fruits->setEditing(true);
    stage.advance(0.2);
    stage.drag(stage.at(0, 0, 200), {200, to.y + 10});
    stage.advance(1);
    require(stage.fruits->rows[0][0] == "Apple", "And only from their control");
    const auto carry = [&](lightmorph::Point start, lightmorph::Point end) {
        stage.send(PointerPhase::Began, start);
        stage.advance(0.2);
        for (int step = 1; step <= 10; ++step) {
            stage.send(PointerPhase::Moved, {start.x, std::lerp(start.y, end.y, step / 10.0)});
        }
    };
    // Held near its bottom edge.
    const auto grip = stage.at(0, 0, -24);
    const auto apple = stage.cell(0, 0);
    const lightmorph::Point end{to.x, stage.at(0, 2, -24).y + 25};
    carry({grip.x, grip.y + 15}, end);
    require(
        near(stage.centerOf(apple).y, end.y - 15, 0.5), "The row goes with the finger, from where it was held"
    );
    stage.send(PointerPhase::Ended, end);
    stage.advance(1);
    require(
        stage.fruits->rows[0] == std::vector<std::string>{"Banana", "Cherry", "Apple"},
        "Which carries the row after a moment"
    );
}

void scrollsWhileARowMoves() {
    Stage stage(TableViewStyle::Plain, [](Fruits &fruits) {
        fruits.rows = {std::vector<std::string>(60, "Fruit")};
        fruits.rows[0][0] = "Apple";
        fruits.headers = {""};
    });
    stage.fruits->setEditing(true);
    stage.advance(0.2);
    const auto table = stage.table();
    const double start = table->contentOffset().y;
    const auto grip = stage.at(0, 0, -24);
    const auto row = stage.cell(0, 0);
    stage.send(PointerPhase::Began, grip);
    stage.advance(0.2);
    for (const double y : {200.0, 400.0, 600.0, 760.0}) {
        stage.send(PointerPhase::Moved, {grip.x, y});
    }
    require(near(stage.centerOf(row).y, 760, 0.5), "The row stays at the finger");
    require(near(table->contentOffset().y, start), "And the rows still, away from the edges");
    // 10 points beyond the edge of the table, with half of the row.
    const double height = row->bounds().size.height;
    stage.send(PointerPhase::Moved, {grip.x, 800 + 10 - height / 2});
    stage.advance(0.1);
    const double before = table->contentOffset().y;
    stage.advance(1);
    require(
        near(table->contentOffset().y - before, 150, 4), "Past one, they scroll by 3 points in every 20 ms"
    );
    require(near(stage.centerOf(row).y, 810 - height / 2, 0.5), "Under the row, which does not move");
    stage.send(PointerPhase::Moved, {grip.x, 799});
    stage.advance(8);
    const double last = table->contentSize().height - 800 + table->adjustedContentInset().bottom_;
    require(near(table->contentOffset().y, last, 0.5), "Up to the last one");
    stage.send(PointerPhase::Ended, {grip.x, 799});
    stage.advance(1);
    require(stage.fruits->rows[0].back() == "Apple", "After which it is dropped");
}

void slidesOverTheIndex() {
    Stage stage(TableViewStyle::Plain, [](Fruits &fruits) {
        fruits.rows.clear();
        fruits.headers.clear();
        for (char letter = 'A'; letter <= 'Z'; ++letter) {
            fruits.rows.push_back(std::vector<std::string>(8, std::string(1, letter) + "nn"));
            fruits.headers.push_back(std::string(1, letter));
            fruits.index.push_back(std::string(1, letter));
        }
    });
    require(labelWithText(stage.table(), "Q") != nullptr, "The letters are on the edge");
    const auto label = labelWithText(stage.table(), "Q");
    const auto point = stage.centerOf(label);
    require(point.x > 380, "The trailing one");
    const int before = stage.fruits->scrolls;
    stage.send(PointerPhase::Began, stage.centerOf(labelWithText(stage.table(), "K")));
    stage.send(PointerPhase::Moved, point);
    stage.send(PointerPhase::Ended, point);
    stage.advance(0.2);
    const auto visible = stage.table()->indexPathsForVisibleRows();
    require(
        std::ranges::min(visible).section == 'Q' - 'A',
        "Sliding over them scrolls to the letter's section, not " +
            std::to_string(std::ranges::min(visible).section) + "/" +
            std::to_string(std::ranges::min(visible).item)
    );
    require(stage.fruits->scrolls > before, "And the delegate hears the scrolling");
    require(near(stage.centerOf(label).y, point.y, 1), "The index stays in place");
}

void editButton() {
    Stage stage;
    const auto item = stage.fruits->editButtonItem();
    require(item->title() == "Edit" && item == stage.fruits->editButtonItem(), "One item");
    item->performAction();
    require(item->title() == "Done" && stage.table()->isEditing(), "Turns editing on");
    item->performAction();
    require(item->title() == "Edit" && !stage.table()->isEditing(), "And off");
}

void appliesSnapshots() {
    ComponentScene scene;
    auto table = std::make_shared<TableView>();
    scene.root->view()->addSubview(table);
    table->setFrame({0, 0, 400, 800});
    table->registerCell("cell", [] { return std::make_shared<TableViewCell>(); });
    using Source = TableViewDiffableDataSource<int, std::string>;
    const auto source = std::make_shared<Source>(
        table, [](TableView &view, const IndexPath &indexPath, const std::string &item) {
            const auto cell = view.dequeueReusableCell("cell", indexPath);
            auto content = cell->defaultContentConfiguration();
            content.text = item;
            cell->setContentConfiguration(std::make_shared<ListContentConfiguration>(content));
            return cell;
        }
    );
    table->setDataSource(source);
    Source::Snapshot snapshot;
    snapshot.appendSections({0});
    snapshot.appendItems({"One", "Two"}, 0);
    source->apply(snapshot, false);
    scene.advance(0.1);
    require(labelWithText(table, "Two") != nullptr, "It shows the snapshot");
    snapshot.deleteItems({"One"});
    source->apply(snapshot);
    scene.advance(1.5);
    require(table->numberOfRowsInSection(0) == 1, "And the next one");
    require(source->itemIdentifierForIndexPath({0, 0}) == "Two", "By item");
}

// Rows laid out outside of the window, whose safe area covers them, are laid out again on their way in.
void comesInFromASide() {
    ComponentScene f;
    auto traits = f.scene->traitCollection();
    traits.userInterfaceIdiom = UserInterfaceIdiom::Phone;
    f.scene->setTraitCollection(traits);
    const auto navigation = std::make_shared<NavigationController>();
    navigation->setViewControllers({std::make_shared<ViewController>()});
    f.window->setRootViewController(navigation);
    f.advance(0.1);
    const auto fruits = std::make_shared<Fruits>(TableViewStyle::Plain);
    navigation->pushViewController(fruits);
    f.advance(1.5);
    const auto label = labelWithText(fruits->tableView(), "Apple");
    require(label && label->bounds().size.width > 30, "The row shows its text");
}

// Behind the rows there is the color of the table, and not that of its style.
void hasItsOwnBackground() {
    ComponentScene f;
    const auto fruits = std::make_shared<Fruits>(TableViewStyle::Plain);
    const auto clear = Color::white().withAlphaComponent(0);
    fruits->tableView()->setBackgroundColor(clear);
    f.window->setRootViewController(fruits);
    f.advance(0.1);
    const auto behind = all<detail::list::ListBackgroundView>(fruits->tableView());
    require(!behind.empty(), "The sections have a background");
    for (const auto &view : behind) {
        require(view->backgroundColor() == clear, "The style paints over the color of the table");
    }
    require(fruits->tableView()->backgroundColor() == clear, "The table loses its color");
}
} // namespace

int main() {
    const std::pair<const char *, void (*)()> tests[] = {
        {"sections", showsSections},
        {"separators", separatesRowsOnce},
        {"selection", selectsRows},
        {"details", tapsDetails},
        {"heights", sizesRows},
        {"known heights", knowsTheHeightOfEveryRow},
        {"minus", deletesWithTheMinus},
        {"content", movesTheContentOnce},
        {"insert", inserts},
        {"swipe", swipesToDelete},
        {"swipe back", swipesAndGoesBack},
        {"wheel", scrollsWithTheWheel},
        {"push", comesInFromASide},
        {"background", hasItsOwnBackground},
        {"autoscroll", scrollsWhileARowMoves},
        {"move", movesRows},
        {"index", slidesOverTheIndex},
        {"edit button", editButton},
        {"snapshots", appliesSnapshots},
    };
    int failures = 0;
    for (const auto &[name, test] : tests) {
        try {
            test();
        } catch (const std::exception &error) {
            std::cerr << "FAILED " << name << ": " << error.what() << '\n';
            ++failures;
        }
    }
    return failures;
}
