//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Gallery/Text/GalleryLabel.h"

std::shared_ptr<morphglass::Label>
makeGalleryLabel(std::string text, double fontSize, bool emphasized, size_t lines) {
    auto label = std::make_shared<morphglass::Label>();
    label->setFont(
        morphglass::Font::systemFont(
            fontSize, emphasized ? morphglass::FontWeight::Bold : morphglass::FontWeight::Regular
        )
    );
    label->setNumberOfLines(lines);
    label->setText(std::move(text));
    return label;
}
