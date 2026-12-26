//
//  Created by ktiays on 2026/9/24.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Menus/MenuElement/MenuElement.h"

namespace morphglass {
MenuElement::MenuElement(std::string title, std::shared_ptr<const Image> image)
    : title_(std::move(title)), image_(std::move(image)) {}

MenuElement::~MenuElement() = default;

void MenuElement::setSubtitle(std::string subtitle) {
    subtitle_ = std::move(subtitle);
}
} // namespace morphglass
