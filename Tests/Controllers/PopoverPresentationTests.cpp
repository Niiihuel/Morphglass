//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "UiUi/Controllers/AlertController/AlertController.h"
#include "UiUi/Controllers/Presentation/PopoverPresentationController.h"
#include "UiUi/Controllers/Presentation/SheetPresentationController.h"
#include <iostream>

using namespace uiui;
using namespace uiui::testing;

namespace {
struct Stage : ComponentScene {
    std::shared_ptr<View> source = std::make_shared<View>();
    std::shared_ptr<ViewController> content = std::make_shared<ViewController>();

    Stage() : ComponentScene({1000, 700}) {
        root->view()->addSubview(source);
        content->setModalPresentationStyle(PresentationStyle::Popover);
        content->setPreferredContentSize({240, 160});
    }

    // Opens it from a source and returns its frame.
    ipr::Rect open(ipr::Rect from, PopoverArrowDirection permitted = PopoverArrowDirection::Any) {
        source->setFrame(from);
        const auto popover = content->popoverPresentationController();
        popover->setSourceView(source);
        popover->setPermittedArrowDirections(permitted);
        popover->setAdaptsToSheet(false);
        root->present(content);
        advance(1);
        return popover->frameOfPresentedViewInContainerView();
    }

    PopoverArrowDirection direction() const {
        return content->popoverPresentationController()->arrowDirection();
    }
};

void opensNextToItsSource() {
    Stage below;
    auto frame = below.open({400, 100, 60, 40});
    require(
        below.direction() == PopoverArrowDirection::Up && frame.origin.y >= 140, "Below, with room there"
    );
    require(near(frame.origin.x + frame.size.width / 2, 430), "Centered on the source");
    require(frame.size == ipr::Size{240, 160}, "At its preferred size");
    Stage above;
    frame = above.open({400, 600, 60, 40});
    require(
        above.direction() == PopoverArrowDirection::Down && frame.origin.y + 160 <= 600,
        "Above, at the bottom"
    );
    Stage side;
    frame = side.open({900, 300, 60, 40}, PopoverArrowDirection::Left | PopoverArrowDirection::Right);
    require(
        side.direction() == PopoverArrowDirection::Right && frame.origin.x + 240 <= 900, "Only at a side"
    );
    Stage corner;
    frame = corner.open({970, 10, 20, 20});
    require(frame.origin.x + frame.size.width <= 990, "Inside the margins");
    corner.content->setPreferredContentSize({300, 200});
    corner.advance();
    const auto view = corner.content->popoverPresentationController()->presentedView();
    require(near(view->bounds().size.width, 300), "It follows the preferred size");
}

class Gate final : public PopoverPresentationController::Delegate {
    public:
    bool allows = false;
    int dismissals = 0;

    bool popoverPresentationControllerShouldDismiss(PopoverPresentationController &) override {
        return allows;
    }

    void popoverPresentationControllerDidDismiss(PopoverPresentationController &) override {
        ++dismissals;
    }
};

void closesFromOutside() {
    Stage stage;
    const auto gate = std::make_shared<Gate>();
    stage.content->popoverPresentationController()->setDelegate(gate);
    const auto frame = stage.open({400, 100, 60, 40});
    stage.tap({frame.origin.x + 20, frame.origin.y + 20});
    stage.advance(1);
    require(stage.root->presentedViewController() == stage.content, "A tap inside keeps it");
    stage.tap({50, 600});
    stage.advance(1);
    require(stage.root->presentedViewController() == stage.content, "The delegate may refuse");
    gate->allows = true;
    stage.tap({50, 600});
    stage.advance(1);
    require(!stage.root->presentedViewController() && gate->dismissals == 1, "A tap outside closes it");
    stage.open({400, 100, 60, 40});
    require(stage.root->presentedViewController() == stage.content, "It opens again");
}

void adaptsToASheet() {
    ComponentScene scene;
    TraitCollection traits = scene.window->traitCollection();
    traits.horizontalSizeClass = UserInterfaceSizeClass::Compact;
    scene.scene->setTraitCollection(traits);
    scene.advance();
    auto content = std::make_shared<ViewController>();
    content->setModalPresentationStyle(PresentationStyle::Popover);
    require(content->popoverPresentationController() != nullptr, "It is made before presenting");
    scene.root->present(content, false);
    scene.advance(1);
    require(content->sheetPresentationController() != nullptr, "A sheet, where the width is compact");
}

void anchorsAnActionSheet() {
    Stage stage;
    stage.source->setFrame({400, 100, 60, 40});
    const auto sheet = AlertController::create("Photo", "", AlertController::Style::ActionSheet);
    int cancelled = 0;
    sheet->addAction(AlertAction::create("Share", AlertAction::Style::Default));
    sheet->addAction(AlertAction::create("Cancel", AlertAction::Style::Cancel, [&](auto &) { ++cancelled; }));
    sheet->setModalPresentationStyle(PresentationStyle::Popover);
    sheet->popoverPresentationController()->setSourceView(stage.source);
    sheet->setModalInPresentation(true);
    stage.root->present(sheet, false);
    stage.advance();
    stage.tap({50, 600});
    stage.advance(1);
    require(stage.root->presentedViewController() == sheet, "Modal, it stays");
    sheet->setModalInPresentation(false);
    stage.tap({50, 600});
    stage.advance(1);
    require(cancelled == 1 && !stage.root->presentedViewController(), "A tap outside cancels it once");
}
} // namespace

int main() {
    try {
        opensNextToItsSource();
        closesFromOutside();
        adaptsToASheet();
        anchorsAnActionSheet();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
