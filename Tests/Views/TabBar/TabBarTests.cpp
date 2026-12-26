//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Views/TabBar/TabBar.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/Label/Label.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

// As the bar of a tablet with more tabs than fit.
void pagesTurn(bool rtl) {
    ComponentScene f({834, 400});
    const auto bar = std::make_shared<TabBar>();
    if (rtl) {
        bar->setSemanticContentAttribute(SemanticContentAttribute::ForceRightToLeft);
    }
    std::vector<TabBarItem> items;
    for (int index = 0; index < 12; ++index) {
        TabBarItem item{std::to_string(index), "Tab"};
        item.width = 110;
        items.push_back(item);
    }
    items.push_back({"search", "Search"});
    items.back().width = 48;
    items.back().pinned = true;
    bar->setItems(items);
    require(near(bar->sizeThatFits({2000, 44}).width, 1376), "All the items do not count");
    bar->setFrame({154, 20, 526, 44});
    f.root->view()->addSubview(bar);
    f.advance();
    const auto platter = bar->itemPlatterView();
    const auto width = [&] { return platter->bounds().size.width; };
    // 526 less both ends, the search and the next page's button has room for four, and with two for three.
    require(bar->numberOfPages() == 4 && bar->currentPage() == 0, "The items are not in four pages");
    require(near(width(), 8 + 440 + 48 + 26.5), "The platter is not as wide as its page");
    require(near(platter->center().x, 263), "The platter is not in the middle");
    // From the leading edge of the platter.
    const auto place = [&](size_t index) {
        const double x = bar->itemViews()[index]->center().x;
        return rtl ? width() - x : x;
    };
    require(near(place(0), 59) && near(place(12), 4 + 440 + 24), "The search does not follow the page");
    const auto at = [&](double fromLeading) {
        const double start = 154 + 263 - width() / 2;
        return lightmorph::Point{rtl ? start + width() - fromLeading : start + fromLeading, 42};
    };

    f.tap(at(width() - 13));
    f.advance(1);
    require(bar->currentPage() == 1 && bar->selectedIndex() == 0, "The button does not turn the page");
    require(near(width(), 8 + 330 + 48 + 53), "The second page has no button at each end");
    require(near(place(4), 26.5 + 59), "The second page does not begin with the fifth item");
    f.tap(at(26.5 + 59));
    f.advance(1);
    require(bar->selectedIndex() == 4 && bar->currentPage() == 1, "An item of the second page is not chosen");
    const auto lens = bar->selectionRect();
    require(near(lens.size.width, 110, 1), "The selection is not as wide as its item");

    // A finger moves the row, and chooses nothing.
    f.drag(at(300), {at(300).x + (rtl ? 90 : -90), 42});
    f.advance(1);
    require(bar->currentPage() == 2 && bar->selectedIndex() == 4, "A drag does not turn the page");
    require(near(place(7), 26.5 + 59), "The third page does not begin with the eighth item");
    f.tap(at(width() - 13));
    f.advance(1);
    require(bar->currentPage() == 3, "The last page does not come");
    require(near(place(11), 26.5 + 4 + 385), "The last page does not end with the last item");
    require(near(width(), 8 + 440 + 48 + 26.5), "The last page has a button for the next");

    // What is chosen from outside is seen.
    bar->setSelectedIndex(1);
    f.advance(1);
    require(bar->currentPage() == 0 && near(place(1), 169), "The page of the selection does not come");
    // With room for all of them there are no pages.
    bar->setFrame({0, 20, 1400, 44});
    f.advance();
    require(bar->numberOfPages() == 1 && near(width(), 1400), "The pages stay with room for all the items");
}
} // namespace

int main() try {
    pagesTurn(false);
    pagesTurn(true);
    ComponentScene f;
    auto bar = std::make_shared<TabBar>();
    bar->setItems({{"inbox", "Inbox", nullptr, true, nullptr, "5"}, {"drafts", "Drafts"}});
    bar->setFrame({105, 500, 188, 62});
    f.root->view()->addSubview(bar);
    f.advance();
    auto platter = bar->itemPlatterView();
    auto badge = std::dynamic_pointer_cast<Label>(platter->subviews().back());
    require(
        badge && badge->text() == "5" && !badge->isUserInteractionEnabled(),
        "The badge does not intercept taps"
    );
    const auto width = badge->bounds().size.width;
    const auto buttons = bar->itemViews();
    bar->setSelectedIndex(1);
    bar->setBadgeValue(0, "99+");
    bar->setBadgeColor(0, Color::systemBlue());
    f.advance();
    require(
        badge->bounds().size.width > width && badge->text() == "99+", "The badge expands for longer text"
    );
    require(
        bar->itemViews() == buttons && bar->selectedIndex() == 1,
        "A badge change keeps the controls and selection"
    );
    bar->setBadgeValue(0, "");
    f.advance();
    require(near(badge->bounds().size.width, width) && badge->text().empty(), "An empty badge is a disc");
    bar->setBadgeValue(0, std::nullopt);
    require(!badge->superview() && !bar->items()[0].badgeValue, "Null removes the badge");
    bar->setBadgeValue(1, "1");
    require(bar->selectedItem()->badgeValue == "1", "The selected item reports live changes");
    bar->setItems({});
    require(platter->subviews().size() == 2, "The lens and content remain when items are removed");
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
