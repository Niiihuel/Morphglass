//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/ControlGroup/ControlGroupDemo.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ControlGroup/ControlGroup.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/Link/Link.h"
#include "Morphglass/Views/PasteControl/PasteControl.h"

using namespace morphglass;

std::vector<GallerySection> controlGroupDemoSections() {
    auto result = std::make_shared<Label>();
    result->setText("Nothing tapped yet");
    result->setTextColor(Color::secondaryLabel());
    result->setTextAlignment(TextAlignment::Center);
    const auto say = [weak = std::weak_ptr(result)](std::string text) {
        if (const auto label = weak.lock()) {
            label->setText(std::move(text));
        }
    };
    const auto button = [say](const char *title, const char *symbol) {
        auto view = std::make_shared<Button>(ButtonType::System);
        ButtonConfiguration configuration;
        if (*symbol) {
            configuration.image = Image::systemNamed(symbol);
        } else {
            configuration.title = title;
        }
        view->setConfiguration(std::move(configuration));
        view->setAction([say, title](const auto &) { say(title); });
        return view;
    };
    return {
        {"Groups",
         {GalleryRow::sample(
              ControlGroup::create(
                  {button("Undo", "arrow.uturn.backward"),
                   button("Redo", "arrow.uturn.forward"),
                   button("Share", "square.and.arrow.up")}
              ),
              44
          ),
          GalleryRow::sample(
              ControlGroup::create({button("Cut", ""), button("Copy", ""), button("Paste", "")}), 44
          ),
          GalleryRow::sample(result)},
         "The buttons share one capsule in equal parts."},
        {"Links",
         {GalleryRow::sample(
             Link::create("Apple's Human Interface Guidelines", "https://developer.apple.com/design/")
         )},
         "A link opens its address where the platform opens them."},
        {"Paste",
         {GalleryRow::value("Icon and Label", PasteControl::create(say)),
          GalleryRow::value("Label", PasteControl::create(say, PasteControlDisplayMode::LabelOnly)),
          GalleryRow::value("Icon", PasteControl::create(say, PasteControlDisplayMode::IconOnly))},
         "The control hands over the text of the pasteboard."}
    };
}
