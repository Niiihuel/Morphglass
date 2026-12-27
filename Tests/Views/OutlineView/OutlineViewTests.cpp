//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Views/CollectionViewListCell/CollectionViewListCell.h"
#include "Morphglass/Views/OutlineView/OutlineView.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

void expandsNodes() {
    ComponentScene f;
    const auto outline = OutlineView::create({
        {.title = "Documents",
         .children = {{.title = "Letters", .children = {{.title = "To Ada"}}}, {.title = "Notes"}}},
        {.title = "Music", .children = {{.title = "Songs"}}, .isExpanded = true},
        {.title = "Trash"},
    });
    outline->setFrame({0, 0, 400, 800});
    f.root->view()->addSubview(outline);
    std::vector<OutlineView::Path> selected;
    int toggles = 0;
    outline->setSelectionHandler([&](const auto &path) { selected.push_back(path); });
    outline->setExpansionHandler([&](const auto &, bool) { ++toggles; });
    f.advance(0.1);
    require(outline->numberOfItemsInSection(0) == 4, "Only expanded nodes show their children");
    require(outline->cellForNode({1, 0})->indentationLevel() == 1, "One level inside");
    require(!outline->cellForNode({0, 0}), "The others have no cell");
    const double trash = f.centerOf(outline->cellForNode({2})).y;
    f.tap(f.centerOf(outline->cellForNode({0})));
    require(toggles == 1 && outline->node({0}).isExpanded, "A tap expands");
    f.advance(0.05);
    const double moving = f.centerOf(outline->cellForNode({2})).y;
    f.advance(1);
    const double moved = f.centerOf(outline->cellForNode({2})).y;
    require(moving > trash && moving < moved, "The rows below make room little by little");
    require(outline->numberOfItemsInSection(0) == 6, "For its children, but not for theirs");
    require(outline->cellForNode({0})->isExpanded(), "Its chevron turns");
    f.tap(f.centerOf(outline->cellForNode({0, 1})));
    require(selected == std::vector<OutlineView::Path>{{0, 1}}, "A node without children is selected");
    outline->setExpanded({0, 0}, true);
    f.advance(0.1);
    require(outline->numberOfItemsInSection(0) == 7 && toggles == 1, "By code too, without telling");
    outline->setExpanded({0}, false);
    outline->setExpanded({0}, true);
    f.advance(0.1);
    require(outline->cellForNode({0, 0, 0}) != nullptr, "What was inside stays expanded");
    bool threw = false;
    try {
        outline->node({7});
    } catch (const std::out_of_range &) {
        threw = true;
    }
    require(threw, "There is no such node");
}

void showsSections() {
    ComponentScene f;
    const auto outline = OutlineView::create({
        {.title = "Loose"},
        {.title = "Apple", .children = {{.title = "Green"}, {.title = "Red"}}, .header = "A"},
        {.title = "Apricot"},
        {.title = "Banana", .header = "B"},
    });
    outline->setFrame({0, 0, 400, 800});
    f.root->view()->addSubview(outline);
    f.advance(0.1);
    require(
        outline->numberOfSections() == 3 && outline->numberOfItemsInSection(1) == 2, "A header begins one"
    );
    const double banana = f.centerOf(outline->cellForNode({3})).y;
    outline->setExpanded({1}, true, true);
    f.advance(1);
    require(outline->numberOfItemsInSection(1) == 4, "A node opens in its own section");
    require(f.centerOf(outline->cellForNode({3})).y > banana + 80, "And moves those below");
    outline->setNodes({{.title = "Alone"}});
    f.advance(0.1);
    require(outline->numberOfSections() == 1 && outline->cellForNode({0}), "Other nodes have none");
}

// Children stay whole and next to what is below them, and do not show above their parent.
void unrollsRows() {
    ComponentScene f;
    const auto outline = OutlineView::create({
        {.title = "Documents", .children = {{.title = "Letters"}, {.title = "Notes"}}},
        {.title = "Trash"},
    });
    outline->setFrame({0, 0, 400, 800});
    f.root->view()->addSubview(outline);
    f.advance(0.1);
    const auto parent = outline->cellForNode({0});
    const auto trash = outline->cellForNode({1});
    const double row = parent->bounds().size.height;
    const double closed = f.centerOf(trash).y;
    const auto check = [&](const char *when) {
        const auto notes = outline->cellForNode({0, 1});
        require(notes && notes->alpha() == 1, when);
        require(near(f.centerOf(notes).y, f.centerOf(trash).y - row, 0.01), when);
        require(notes->superview() != outline, "What is still beneath the parent is cut");
    };
    outline->setExpanded({0}, true, true);
    f.advance(0.05);
    require(f.centerOf(trash).y > closed + 5, "It opens");
    check("Opening");
    // Closed and opened again before it ends.
    outline->setExpanded({0}, false, true);
    f.advance(0.05);
    outline->setExpanded({0}, true, true);
    check("Opening again");
    f.advance(0.05);
    check("Still opening");
    f.advance(1);
    require(near(f.centerOf(trash).y, closed + 2 * row, 0.01), "Open");
    const auto children = outline->subviews();
    require(outline->cellForNode({0, 1})->superview() == outline, "The rows go back to the list");
    outline->setExpanded({0}, false, true);
    f.advance(1);
    require(near(f.centerOf(trash).y, closed, 0.01), "Closed");
    require(outline->subviews().size() <= children.size(), "And nothing else stays");
}

// The last group of a card: the card is as round while its rows come and go.
void unrollsRowsAtTheEndOfACard() {
    ComponentScene f;
    const auto outline = OutlineView::create(
        {{.title = "Trash"}, {.title = "Documents", .children = {{.title = "Letters"}, {.title = "Notes"}}}},
        CollectionLayoutListAppearance::InsetGrouped
    );
    outline->setFrame({0, 0, 400, 800});
    f.root->view()->addSubview(outline);
    f.advance(0.1);
    const auto parent = outline->cellForNode({1});
    const auto lowerCorners = [](const View &view) { return view.layer()->cornerRadii().bottomLeft; };
    const double radius = lowerCorners(*parent);
    require(radius > 10, "A closed group at the end of a card has round corners");
    std::shared_ptr<View> notes;
    const auto moves = [&](const char *when) {
        const auto rows = notes ? notes->superview() : nullptr;
        const auto shape = parent->mask();
        require(rows && rows != outline && shape, when);
        require(lowerCorners(*parent) == 0, "The row is not round where its rows come out");
        require(near(lowerCorners(*shape), radius) && near(lowerCorners(*rows), radius), when);
        const auto bottom = [&](const View &view) {
            const auto bounds = view.bounds();
            const auto point = view.convertPointToView({0, bounds.origin.y + bounds.size.height}, outline);
            return point ? point->y : -1;
        };
        require(near(bottom(*shape), bottom(*rows), 0.01), "The corners leave the edge of the rows");
        require(near(bottom(*shape), bottom(*notes), 0.01), "The edge leaves the last row");
    };
    outline->setExpanded({1}, true, true);
    notes = outline->cellForNode({1, 1});
    for (int frame = 0; frame < 4; ++frame) {
        f.advance();
        moves("Opening");
    }
    outline->setExpanded({1}, false, true);
    f.advance();
    moves("Closing before it opened");
    outline->setExpanded({1}, true, true);
    f.advance(1);
    require(!parent->mask() && lowerCorners(*parent) == 0, "Open, the row has nothing left");
    notes = outline->cellForNode({1, 1});
    require(near(lowerCorners(*notes), radius), "The last row is the round one");
    outline->setExpanded({1}, false, true);
    for (int frame = 0; frame < 4; ++frame) {
        f.advance();
        moves("Closing");
    }
    f.advance(1);
    require(!parent->mask() && near(lowerCorners(*parent), radius), "Closed, the row is round again");
}

// A group with more rows than fit: what is below it stays next to it, instead of running ahead.
void unrollsRowsThatDoNotFit() {
    ComponentScene f({400, 400});
    std::vector<OutlineNode> faces(40, {.title = "Face"});
    const auto outline = OutlineView::create(
        {{.title = "Family", .children = faces, .header = "A"}, {.title = "Other", .header = "B"}},
        CollectionLayoutListAppearance::InsetGrouped
    );
    outline->setFrame({0, 0, 400, 400});
    f.root->view()->addSubview(outline);
    f.advance(0.1);
    const auto parent = outline->cellForNode({0});
    const auto other = outline->cellForNode({1});
    const double gap = f.centerOf(other).y - f.centerOf(parent).y;
    const auto distance = [&] {
        const auto shape = parent->mask();
        require(shape != nullptr, "The family is one shape with its faces");
        const auto edge = shape->convertPointToView({0, shape->bounds().size.height}, outline);
        const auto below = outline->cellForNode({1});
        require(edge && (below || other), "The other family is on its way");
        return (below ? below : other)->center().y - edge->y + parent->bounds().size.height / 2;
    };
    outline->setExpanded({0}, true, true);
    for (int frame = 0; frame < 4; ++frame) {
        f.advance();
        require(near(distance(), gap, 0.01), "What is below runs ahead of the rows that open");
    }
    f.advance(1);
    require(!outline->cellForNode({1}), "Open, it is out of sight");
    outline->setExpanded({0}, false, true);
    for (int frame = 0; frame < 4; ++frame) {
        f.advance();
        require(near(distance(), gap, 0.01), "What is below lags behind the rows that close");
    }
    f.advance(1);
    require(near(f.centerOf(outline->cellForNode({1})).y - f.centerOf(parent).y, gap, 0.01), "Closed");
}

// A sidebar's rows as iPadOS 27's, with a group whose arrow is at the end.
void looksLikeATabletSidebar() {
    for (const auto appearance :
         {CollectionLayoutListAppearance::Sidebar, CollectionLayoutListAppearance::SidebarPlain}) {
        ComponentScene f({834, 1210});
        f.becomePad();
        const auto outline = OutlineView::create(
            {{.title = "Home"},
             {.title = "Photos"},
             {.title = "Library", .children = {{.title = "Shared"}}, .isExpanded = true, .isGroup = true}},
            appearance
        );
        f.root->view()->addSubview(outline);
        outline->setFrame({0, 0, 320, 800});
        outline->setSelectedNode(OutlineView::Path{0});
        f.advance(0.5);
        const auto fill = [&](size_t node) {
            const auto cell = outline->cellForNode({node});
            return cell->defaultBackgroundConfiguration()
                .updated(cell->configurationState())
                .resolvedBackgroundColor(Color::tintColor());
        };
        require(fill(0) == Color::tintColor() && fill(1) != Color::tintColor(), "The chosen row is tinted");
        require(outline->numberOfSections() == 2, "A group is a section");
        const auto group = outline->cellForNode({2});
        const double below = f.centerOf(outline->cellForNode({2, 0})).y;
        require(below > f.centerOf(group).y, "Its nodes are under its title");
        f.tap(f.centerOf(group));
        f.advance(1);
        require(!outline->node({2}).isExpanded && !outline->cellForNode({2, 0}), "Which closes it");
        require(fill(0) == Color::tintColor(), "And is not chosen");
    }
}

// With a mouse the row that is pressed is often beside the chosen one.
void separatesTheRowsOfADesktopSidebar() {
    ComponentScene f({834, 1210});
    const auto outline = OutlineView::create(
        {{.title = "Home"}, {.title = "Photos"}}, CollectionLayoutListAppearance::Sidebar
    );
    f.root->view()->addSubview(outline);
    outline->setFrame({0, 0, 320, 800});
    const auto gap = [&](UserInterfaceIdiom idiom) {
        auto traits = f.scene->traitCollection();
        traits.userInterfaceIdiom = idiom;
        f.scene->setTraitCollection(traits);
        f.advance(0.5);
        const auto insets = outline->cellForNode({0})->defaultBackgroundConfiguration().backgroundInsets;
        return insets.top + insets.bottom;
    };
    require(gap(UserInterfaceIdiom::Mac) == 4, "Their shapes do not touch");
    require(gap(UserInterfaceIdiom::Pad) == 0, "On a tablet they fill the row");
}
} // namespace

int main() {
    try {
        expandsNodes();
        unrollsRows();
        unrollsRowsAtTheEndOfACard();
        unrollsRowsThatDoNotFit();
        showsSections();
        looksLikeATabletSidebar();
        separatesTheRowsOfADesktopSidebar();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
