//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/ColorWell/ColorWellDemo.h"
#include "Morphglass/Views/ColorWell/ColorWell.h"
#include "Morphglass/Views/Label/Label.h"

using namespace morphglass;

std::vector<GallerySection> colorWellDemoSections() {
    auto sample = std::make_shared<Label>();
    sample->setText("Aurora");
    sample->setFont(Font::systemFont(44, FontWeight::Bold));
    sample->setTextAlignment(TextAlignment::Center);
    sample->setTextColor(Color::systemIndigo());

    const auto well = [](std::optional<Color> color) {
        auto view = std::make_shared<ColorWell>();
        view->setSelectedColor(std::move(color));
        return view;
    };
    const auto text = well(Color::systemIndigo());
    text->setTitle("Text Color");
    text->addAction(
        [sample](const std::shared_ptr<Control> &sender) {
            sample->setTextColor(static_cast<const ColorWell &>(*sender).selectedColor().value_or(Color()));
        },
        ControlEvent::ValueChanged
    );
    const auto opaque = well(Color::systemGreen());
    opaque->setSupportsAlpha(false);
    const auto disabled = well(Color::systemOrange());
    disabled->setEnabled(false);
    return {
        {"Text", {GalleryRow::sample(sample, 88), GalleryRow::value("Color", text)}, ""},
        {"Variants",
         {GalleryRow::value("Without Opacity", opaque),
          GalleryRow::value("Translucent", well(Color(1, 0.2f, 0.4f, 0.5f))),
          GalleryRow::value("Empty", well(std::nullopt)),
          GalleryRow::value("Disabled", disabled)},
         "A well opens the color picker, which chooses from a grid, a spectrum or the components."}
    };
}
