//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Tips/TipsDemo.h"
#include "UiUi/Application/Window.h"
#include "UiUi/Controllers/TipPopoverController/TipPopoverController.h"
#include "UiUi/Images/Image.h"
#include "UiUi/Views/Button/Button.h"
#include "UiUi/Views/TipView/TipView.h"

using namespace uiui;

namespace {
std::shared_ptr<Tip> albumTip() {
    return Tip::create(
        "album",
        {.title = "Share an Album",
         .message = "Everybody you invite can add photos to it, and comment on them.",
         .image = Image::systemNamed("person.2.fill"),
         .actions = {{"Got It", [](Tip &tip) { tip.invalidate(Tip::InvalidationReason::ActionPerformed); }}}}
    );
}

void present(const std::shared_ptr<View> &source) {
    const auto window = source->window();
    if (!window) {
        return;
    }
    const auto tip = Tip::create(
        "favorite",
        {.title = "Save as a Favorite",
         .message = "Your favorites are kept at the top of the list.",
         .image = Image::systemNamed("star.fill")}
    );
    window->rootViewController()->present(TipPopoverController::create(tip, source), true);
}
} // namespace

std::vector<GallerySection> tipsDemoSections() {
    auto view = TipView::create(albumTip());
    view->setShowsBackground(false);
    // This one waits for its rule.
    auto taps = std::make_shared<int>(0);
    const auto waiting = Tip::create(
        "waiting",
        {.title = "You Found It",
         .message = "A tip can wait until what it says is of use.",
         .image = Image::systemNamed("sparkles")}
    );
    waiting->setRule([taps] { return *taps >= 3; });
    auto waitingView = TipView::create(waiting);
    waitingView->setShowsBackground(false);
    auto star = std::make_shared<Button>(ButtonType::System);
    star->setTitle("Show");
    star->addAction(
        [](const std::shared_ptr<Control> &sender) { present(sender); }, ControlEvent::TouchUpInside
    );
    return {
        {"Inline", {GalleryRow::sample(view)}, "It takes no room once it is closed."},
        {"Popover", {GalleryRow::value("Favorite", star)}, ""},
        {"Rule",
         {GalleryRow::action(
              "Tap Three Times",
              [taps, waiting] {
                  ++*taps;
                  waiting->updateStatus();
              }
          ),
          GalleryRow::sample(waitingView)},
         ""},
    };
}
