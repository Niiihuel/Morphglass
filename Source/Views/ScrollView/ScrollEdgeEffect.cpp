//
//  Created by ktiays on 2026/9/26.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Views/ScrollView/ScrollEdgeEffect.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"

namespace morphglass {
void ScrollEdgeEffect::setStyle(ScrollEdgeEffectStyle style) {
    if (style == style_) {
        return;
    }
    style_ = style;
    owner_.updateEdgeEffects();
}

void ScrollEdgeEffect::setHidden(bool hidden) {
    if (hidden == hidden_) {
        return;
    }
    hidden_ = hidden;
    owner_.updateEdgeEffects();
}
} // namespace morphglass
