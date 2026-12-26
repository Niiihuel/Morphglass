//
//  Created by ktiays on 2026/9/27.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Views/SegmentedControl/Internal/SegmentLabel.h"

namespace morphglass::detail::segmentedControl {
bool SegmentLabel::shouldAnimateProperty(AnimatableProperty property) const {
    return property == AnimatableProperty::Contents || Label::shouldAnimateProperty(property);
}
} // namespace morphglass::detail::segmentedControl
