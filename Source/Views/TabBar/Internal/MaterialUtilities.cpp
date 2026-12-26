//
//  Created by ktiays on 2026/9/20.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Views/TabBar/Internal/MaterialUtilities.h"

namespace morphglass::detail::tabBar {
using namespace lightmorph;

void setGeometry(const std::shared_ptr<Layer> &layer, Rect rect) {
    layer->setBounds({0, 0, rect.size.width, rect.size.height});
    layer->setPosition({rect.origin.x + rect.size.width / 2, rect.origin.y + rect.size.height / 2});
}
} // namespace morphglass::detail::tabBar
