//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/NavigationItem/NavigationItem.h"
#include "Morphglass/Views/NavigationTitleControl/NavigationTitleControl.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include <algorithm>
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

std::shared_ptr<TextField> fieldIn(const std::shared_ptr<View> &view) {
    for (const auto &subview : view->subviews()) {
        if (auto field = std::dynamic_pointer_cast<TextField>(subview)) {
            return field;
        }
    }
    return nullptr;
}

void renaming() {
    ComponentScene scene;
    const auto page = std::make_shared<ViewController>();
    std::vector<std::string> names;
    const auto title =
        NavigationTitleControl::create("Notes", nullptr, [&](const auto &name) { names.push_back(name); });
    page->navigationItem()->setTitleView(title);
    const auto navigation = std::make_shared<NavigationController>();
    navigation->pushViewController(page, false);
    scene.window->setRootViewController(navigation);
    scene.advance(0.5);
    require(
        near(title->center().x, title->superview()->bounds().size.width / 2, 1), "The title is not centered"
    );
    const double width = title->bounds().size.width;
    require(width > 60 && width < 160, "The title is " + std::to_string(width) + " wide");

    const auto field = fieldIn(title);
    title->beginRenaming();
    scene.advance(0.5);
    require(
        field->isFirstResponder() && field->selectedTextRange().length == 5, "The title is not being edited"
    );
    require(title->bounds().size.width > width, "The field has no room to write");
    field->insertText("Ideas");
    scene.key(Key::Return);
    require(
        title->title() == "Ideas" && names == std::vector<std::string>{"Ideas"}, "Return lost the new title"
    );
    require(!title->isRenaming() && !field->isFirstResponder(), "Return did not end the renaming");

    title->beginRenaming();
    field->insertText("Other");
    scene.key(Key::Escape);
    require(
        title->title() == "Ideas" && names.size() == 1 && !title->isRenaming(), "Escape kept the new title"
    );

    title->beginRenaming();
    field->insertText("");
    field->resignFirstResponder();
    require(
        title->title() == "Ideas" && names.size() == 1 && !title->isRenaming(), "An empty title was kept"
    );

    const auto button = RenameButton::create(title);
    button->sendActionsForControlEvents(ControlEvent::PrimaryActionTriggered);
    require(title->isRenaming(), "The button does not start the renaming");
}

// A page whose scroll view begins where the bar ends.
class BelowBar final : public ViewController {
    public:
    std::shared_ptr<ScrollView> scrollView = std::make_shared<ScrollView>();

    protected:
    void viewDidLoad() override {
        ViewController::viewDidLoad();
        scrollView->setContentSize({300, 2000});
        view()->addSubview(scrollView);
    }

    void viewDidLayoutSubviews() override {
        ViewController::viewDidLayoutSubviews();
        const double top = view()->safeAreaInsets().top;
        scrollView->setFrame({0, top, view()->bounds().size.width, view()->bounds().size.height - top});
    }
};

bool showsEdgeEffect(const lightmorph::Layer &layer) {
    return (layer.name() == "ScrollEdgeEffect" && layer.opacity() > 0.01) ||
           std::ranges::any_of(layer.sublayers(), [](const auto &child) { return showsEdgeEffect(*child); });
}

void nothingToBlurBelowTheBar() {
    ComponentScene scene;
    scene.scene->setSafeAreaInsets({52, 0, 0, 0});
    const auto navigation = std::make_shared<NavigationController>();
    navigation->pushViewController(std::make_shared<ViewController>(), false);
    scene.window->setRootViewController(navigation);
    scene.advance(0.5);
    for (const bool animated : {false, true}) {
        const auto page = std::make_shared<BelowBar>();
        page->setTitle("Notes");
        navigation->pushViewController(page, animated);
        scene.advance(2);
        require(
            near(page->scrollView->center().y - page->scrollView->bounds().size.height / 2, 106),
            "The page does not begin below the bar"
        );
        require(!showsEdgeEffect(*page->view()->layer()), "The bar blurs what begins below it");
        // It is placed again below a taller status bar.
        scene.scene->setSafeAreaInsets({72, 0, 0, 0});
        scene.advance(0.5);
        require(
            !showsEdgeEffect(*page->view()->layer()), "The bar blurs what begins below it, after moving down"
        );
        scene.scene->setSafeAreaInsets({52, 0, 0, 0});
        scene.advance(0.5);
    }
}
} // namespace

int main() {
    try {
        renaming();
        nothingToBlurBelowTheBar();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
