//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Tips/TipsDemo.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Controllers/TipPopoverController/TipPopoverController.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/StackView/StackView.h"
#include "Morphglass/Views/TipView/TipView.h"

using namespace morphglass;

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
    auto pointing = TipView::create(
        Tip::create("photo", {.title = "Add a Photo", .message = "It is the picture of the album."})
    );
    pointing->setArrowEdge(ScreenEdge::Bottom);
    auto camera = std::make_shared<ImageView>(
        Image::systemNamed("camera", ImageSymbolConfiguration::withPointSize(24))
    );
    camera->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
    camera->setTintColor(Color::systemBlue());
    auto pointed = StackView::create({pointing, camera});
    pointed->setAxis(Axis::Vertical);
    pointed->setSpacing(4);
    pointed->setBackgroundColor(Color::systemBackground());
    pointed->setLayoutMargins({20, 20, 20, 20});
    pointed->setLayoutMarginsRelativeArrangement(true);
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
        {"With an Arrow", {GalleryRow::card(pointed, 190)}, "It points at what it is about."},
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
