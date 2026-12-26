//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Application/Pasteboard.h"
#include "Morphglass/Controllers/ActivityViewController/ActivityViewController.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/Link/Link.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

// The view whose label has the text and can be pressed.
std::shared_ptr<View> cellWithTitle(const std::shared_ptr<View> &view, const std::string &title) {
    for (const auto &subview : view->subviews()) {
        if (const auto label = std::dynamic_pointer_cast<Label>(subview); label && label->text() == title) {
            return view->alpha() > 0.99 && view->isUserInteractionEnabled() ? view : nullptr;
        }
        if (const auto found = cellWithTitle(subview, title)) {
            return found;
        }
    }
    return nullptr;
}

void sharing(double width) {
    ComponentScene scene({width, 800});
    const auto link = ShareLink::create({.text = "Aconcagua", .url = "https://example.com/peaks?id=1"});
    link->setFrame({100, 100, 120, 40});
    scene.root->view()->addSubview(link);
    std::vector<std::string> performed;
    std::vector<Activity> activities;
    for (const std::string name : {"Print", "Save", "Archive"}) {
        activities.push_back({.identifier = name, .title = name, .perform = [&, name](const auto &) {
                                  performed.push_back(name);
                              }});
    }
    activities.push_back({.identifier = "no", .title = "Impossible", .canPerform = [](const auto &) {
                              return false;
                          }});
    link->setActivities(std::move(activities));
    scene.advance(0.1);
    scene.tap(scene.centerOf(link));
    scene.advance(2);
    const auto shown = scene.root->presentedViewController();
    require(shown != nullptr, "The link presents nothing");
    require(cellWithTitle(shown->view(), "Impossible") == nullptr, "It offers what cannot be done");
    const auto more = cellWithTitle(shown->view(), "View More");
    require(more != nullptr && !cellWithTitle(shown->view(), "Copy"), "It shows more than a row of actions");
    scene.tap(scene.centerOf(more));
    scene.advance(2);
    const auto copy = cellWithTitle(shown->view(), "Copy");
    require(copy != nullptr && !cellWithTitle(shown->view(), "View More"), "The other actions did not show");
    scene.tap(scene.centerOf(copy));
    scene.advance(2);
    require(scene.root->presentedViewController() == nullptr, "It stays after an activity");
    std::string copied;
    Pasteboard::general().loadString([&](std::string text) { copied = std::move(text); });
    require(copied == "Aconcagua\nhttps://example.com/peaks?id=1", "It copied " + copied);
}

// A popover, or a sheet where the width is compact.
void completing(double width) {
    ComponentScene scene({width, 800});
    const auto source = std::make_shared<View>();
    source->setFrame({100, 100, 100, 40});
    scene.root->view()->addSubview(source);
    std::vector<std::optional<std::string>> results;
    bool performed = false;
    const auto present = [&](std::vector<std::string> excluded) {
        auto controller = std::make_shared<ActivityViewController>(
            std::vector<SharedItem>{{.text = "Text"}},
            std::vector<Activity>{
                {.identifier = "note",
                 .title = "Notes",
                 .perform = [&](const auto &) { performed = true; },
                 .category = Activity::Category::Share,
                 .color = Color::systemYellow()}
            }
        );
        controller->setExcludedActivities(std::move(excluded));
        controller->setCompletionHandler([&](const auto &activity) { results.push_back(activity); });
        ActivityViewController::presentFromView(controller, *source);
        scene.advance(2);
        return controller;
    };
    auto controller = present({Activity::copyIdentifier});
    require(!cellWithTitle(controller->view(), "Copy"), "It offers an excluded activity");
    require(!cellWithTitle(controller->view(), "Open in Browser"), "It opens an item without address");
    require(cellWithTitle(controller->view(), "Mail") != nullptr, "It does not mail a text");
    controller->setModalInPresentation(true);
    scene.key(Key::Escape);
    scene.advance(2);
    require(scene.root->presentedViewController() == controller, "Escape dismisses what is modal");
    controller->setModalInPresentation(false);
    require(scene.key(Key::Escape), "Escape does nothing");
    scene.advance(2);
    require(results.size() == 1 && !results[0], "Dismissing it was not reported once");
    controller = present({});
    scene.tap(scene.centerOf(cellWithTitle(controller->view(), "Notes")));
    scene.advance(2);
    require(performed && results.size() == 2 && results[1] == "note", "The activity was not reported");
}

void helping() {
    ComponentScene scene;
    int asked = 0;
    const auto help = HelpLink::create([&] { ++asked; });
    const auto size = help->sizeThatFits({200, 200});
    help->setFrame({100, 100, size.width, size.height});
    scene.root->view()->addSubview(help);
    scene.advance(0.1);
    scene.tap(scene.centerOf(help));
    require(asked == 1, "The help was not shown");
}
} // namespace

int main() {
    try {
        sharing(400);
        sharing(1000);
        completing(400);
        completing(1000);
        helping();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
