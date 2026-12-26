//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Interactions/LargeContentViewerInteraction/LargeContentViewerInteraction.h"
#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/TabBar/TabBar.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

struct Stage : ComponentScene {
    explicit Stage(ContentSizeCategory category) {
        TraitCollection traits;
        traits.preferredContentSizeCategory = category;
        scene->setTraitCollection(traits);
    }

    std::shared_ptr<View> panel() const {
        const auto last = window->subviews().back();
        return last->layer()->name() == "LargeContentViewer" ? last : nullptr;
    }
};

void showing() {
    Stage stage(ContentSizeCategory::AccessibilityLarge);
    const auto button = std::make_shared<Button>(ButtonType::System);
    const auto viewer = std::make_shared<LargeContentViewerInteraction>(LargeContent{"Share", nullptr});
    button->addInteraction(viewer);
    int presses = 0;
    button->setAction([&](const auto &) { ++presses; });
    stage.root->view()->addSubview(button);
    button->setFrame({20, 40, 44, 44});
    stage.advance(0.1);
    stage.send(PointerPhase::Began, {42, 62});
    stage.advance(0.2);
    require(!stage.panel(), "The content is shown at once");
    stage.advance(0.8);
    require(
        stage.panel() && viewer->visibleContent()->title == "Share", "A long press does not show the content"
    );
    stage.send(PointerPhase::Ended, {42, 62});
    stage.advance(0.5);
    require(!stage.panel() && !viewer->visibleContent(), "The content stayed");
    require(presses == 1, "The button does not get the touch");
}

void atOtherSizes() {
    Stage stage(ContentSizeCategory::ExtraLarge);
    const auto view = std::make_shared<View>();
    const auto viewer = std::make_shared<LargeContentViewerInteraction>(LargeContent{"Share", nullptr});
    view->addInteraction(viewer);
    stage.root->view()->addSubview(view);
    view->setFrame({20, 40, 44, 44});
    stage.advance(0.1);
    stage.send(PointerPhase::Began, {42, 62});
    stage.advance(1);
    require(!viewer->isEnabled() && !stage.panel(), "The content is shown for a text that is not so large");
}

void followingInATabBar() {
    Stage stage(ContentSizeCategory::AccessibilityExtraExtraLarge);
    const auto bar = std::make_shared<TabBar>();
    bar->setItems({{.identifier = "a", .title = "Home"}, {.identifier = "b", .title = "Photos"}});
    stage.root->view()->addSubview(bar);
    bar->setFrame({50, 600, 300, 62});
    stage.advance(0.5);
    std::shared_ptr<LargeContentViewerInteraction> viewer;
    for (const auto &interaction : bar->interactions()) {
        if (const auto found = std::dynamic_pointer_cast<LargeContentViewerInteraction>(interaction)) {
            viewer = found;
        }
    }
    require(viewer != nullptr, "The tab bar has no viewer");
    stage.send(PointerPhase::Began, {130, 630});
    stage.advance(0.8);
    require(
        viewer->visibleContent() && viewer->visibleContent()->title == "Home", "The first tab is not shown"
    );
    stage.send(PointerPhase::Moved, {200, 630});
    stage.send(PointerPhase::Moved, {270, 630});
    require(viewer->visibleContent()->title == "Photos", "The content does not follow the finger");
    stage.send(PointerPhase::Ended, {270, 630});
    stage.advance(0.5);
    require(bar->selectedIndex() == 1 && !stage.panel(), "The tab was not selected");
}
} // namespace

int main() {
    try {
        showing();
        atOtherSizes();
        followingInATabBar();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
