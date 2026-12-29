//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/ColorWell/ColorWellDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "Morphglass/Views/ColorWell/ColorWell.h"
#include "Morphglass/Views/Label/Label.h"

using namespace morphglass;

std::shared_ptr<ViewController> makeColorWellDemo() {
    auto sample = std::make_shared<Label>();
    sample->setText("Aurora");
    sample->setFont(Font::systemFont(44, FontWeight::Bold));
    sample->setTextAlignment(TextAlignment::Center);
    sample->setTextColor(Color::systemIndigo());

    auto well = std::make_shared<ColorWell>();
    well->setSelectedColor(Color::systemIndigo());
    well->setTitle("Text Color");
    well->addAction(
        [sample](const std::shared_ptr<Control> &sender) {
            sample->setTextColor(static_cast<const ColorWell &>(*sender).selectedColor().value_or(Color()));
        },
        ControlEvent::ValueChanged
    );
    return makeGalleryStage(
        {GalleryStagePane::column({}, {{sample, {300, 60}}, {well, well->sizeThatFits({})}})}
    );
}
