//
//  Created by ktiays on 2026/10/6.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Feedback/SelectionFeedbackGenerator/SelectionFeedbackGenerator.h"

namespace morphglass {
std::shared_ptr<SelectionFeedbackGenerator> SelectionFeedbackGenerator::create(const std::shared_ptr<View> &view) {
    auto generator = std::make_shared<SelectionFeedbackGenerator>();
    addToView(generator, view);
    return generator;
}

void SelectionFeedbackGenerator::selectionChanged() {
    play(Feedback::SelectionChange{}, std::nullopt);
}

void SelectionFeedbackGenerator::selectionChanged(lightmorph::Point location) {
    play(Feedback::SelectionChange{}, location);
}
} // namespace morphglass
