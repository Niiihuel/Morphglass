//
//  Created by ktiays on 2026/10/6.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Feedback/CanvasFeedbackGenerator/CanvasFeedbackGenerator.h"

namespace morphglass {
std::shared_ptr<CanvasFeedbackGenerator> CanvasFeedbackGenerator::create(const std::shared_ptr<View> &view) {
    auto generator = std::make_shared<CanvasFeedbackGenerator>();
    addToView(generator, view);
    return generator;
}

void CanvasFeedbackGenerator::alignmentOccurred(lightmorph::Point location) {
    play(Feedback::Alignment{}, location);
}

void CanvasFeedbackGenerator::pathCompleted(lightmorph::Point location) {
    play(Feedback::PathCompletion{}, location);
}
} // namespace morphglass
