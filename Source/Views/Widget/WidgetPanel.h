//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/Widget/Widget.h"

namespace morphglass::detail::widget {
inline constexpr lightmorph::Size panelSize{344, 344};

// What a widget is configured in: its name over the controls of the app, and the button that ends it.
std::shared_ptr<View>
makePanel(const Widget &widget, const std::string &identifier, std::function<void()> done);
} // namespace morphglass::detail::widget
