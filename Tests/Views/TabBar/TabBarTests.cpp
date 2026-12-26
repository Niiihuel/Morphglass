//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "UiUi/Views/TabBar/TabBar.h"
#include "UiUi/Views/Label/Label.h"

int main() {
    using namespace uiui;
    using namespace uiui::testing;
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
}
