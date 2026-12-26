//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/Transition/TransitionContext.h"
#include "Morphglass/Controllers/Presentation/PresentationController.h"

namespace morphglass {
class TransitionView final : public View {
    public:
    std::function<lightmorph::Rect(const std::shared_ptr<ViewController> &)> childFrame_;
    std::weak_ptr<TransitionContext> context_;
    std::weak_ptr<PresentationController> presentation_;

    std::shared_ptr<View> hitTest(lightmorph::Point point) override;

    protected:
    bool advanceAnimations(double timestamp) override;
    void layoutSubviews() override;
};
} // namespace morphglass
