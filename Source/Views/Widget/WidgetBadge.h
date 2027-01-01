//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/Control/Control.h"

namespace morphglass::detail::widget {
// The round button at the corner of a widget, which removes it from the desktop or adds it from the gallery.
class Badge final : public Control {
    public:
    enum class Kind { Remove, Add };

    static constexpr double side = 20;
    // How far it is out of the widget's corner.
    static constexpr double overhang = 4;

    static std::shared_ptr<Badge> create(Kind kind);

    private:
    void install(Kind kind);
};

// The sign of widgets, three of them, of 23 by 15 points.
std::shared_ptr<View> makeSign(Color color);
} // namespace morphglass::detail::widget
