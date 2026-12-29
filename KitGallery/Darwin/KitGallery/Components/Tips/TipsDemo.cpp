//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Tips/TipsDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Controllers/TipPopoverController/TipPopoverController.h"
#include "Morphglass/Images/Image.h"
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

std::shared_ptr<ViewController> makeTipsDemo() {
    const auto inlined = TipView::create(albumTip());
    const double height = inlined->sizeThatFits({340, 1000}).height;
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
    const auto stage = makeGalleryStage(
        {{.title = "Inline", .content = inlined, .size = lightmorph::Size{340, height}},
         {.title = "Arrow", .content = pointed, .size = lightmorph::Size{300, 120}},
         GalleryStagePane::column("Popover", {{makeStageButton("Show", present), galleryStageButtonSize}})}
    );
    // A tip is the color of the page of the others.
    stage->view()->setBackgroundColor(Color::systemBackground());
    return stage;
}
