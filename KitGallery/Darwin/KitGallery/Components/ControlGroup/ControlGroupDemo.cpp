//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/ControlGroup/ControlGroupDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ControlGroup/ControlGroup.h"
#include "Morphglass/Views/Link/Link.h"
#include "Morphglass/Views/PasteControl/PasteControl.h"

using namespace morphglass;

namespace {
auto sayingIn(const std::shared_ptr<Label> &caption) {
    return [weak = std::weak_ptr(caption)](std::string text) {
        if (const auto label = weak.lock()) {
            label->setText(std::move(text));
        }
    };
}
} // namespace

std::shared_ptr<ViewController> makeControlGroupDemo() {
    const auto tapped = makeStageCaption("They share one shape");
    const auto button = [say = sayingIn(tapped)](const char *name, const char *symbol) {
        auto view = std::make_shared<Button>(ButtonType::System);
        ButtonConfiguration configuration;
        if (symbol) {
            configuration.image = Image::systemNamed(symbol);
        } else {
            configuration.title = name;
        }
        view->setConfiguration(std::move(configuration));
        view->setAction([say, name](const auto &) { say(name); });
        return view;
    };
    auto group = GalleryStagePane::grid(
        "Group",
        {ControlGroup::create(
             {button("Undo", "arrow.uturn.backward"),
              button("Redo", "arrow.uturn.forward"),
              button("Share", "square.and.arrow.up")}
         ),
         ControlGroup::create({button("Cut", nullptr), button("Copy", nullptr), button("Paste", nullptr)})},
        1,
        {300, 50}
    );
    group.caption = tapped;

    const auto pasted = makeStageCaption("Copy a text first");
    GalleryStagePane paste{
        .title = "Paste",
        .content = PasteControl::create(sayingIn(pasted)),
        .size = lightmorph::Size{110, 44},
        .caption = pasted
    };
    GalleryStagePane link{
        .title = "Link",
        .content = Link::create("Human Interface Guidelines", "https://developer.apple.com/design/"),
        .size = lightmorph::Size{280, 44},
        .caption = makeStageCaption("Opens in the browser")
    };
    return makeGalleryStage({std::move(group), std::move(paste), std::move(link)});
}
