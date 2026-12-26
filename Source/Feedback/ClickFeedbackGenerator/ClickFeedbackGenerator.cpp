//
//  Created by ktiays on 2026/10/6.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Feedback/ClickFeedbackGenerator/ClickFeedbackGenerator.h"

namespace morphglass {
std::shared_ptr<ClickFeedbackGenerator> ClickFeedbackGenerator::create(const std::shared_ptr<View> &view) {
    auto generator = std::make_shared<ClickFeedbackGenerator>();
    addToView(generator, view);
    return generator;
}

void ClickFeedbackGenerator::pressedDown() {
    play(Feedback::PressedDown{}, std::nullopt);
}

void ClickFeedbackGenerator::pressedDown(lightmorph::Point location) {
    play(Feedback::PressedDown{}, location);
}

void ClickFeedbackGenerator::pressedUp() {
    play(Feedback::PressedUp{}, std::nullopt);
}

void ClickFeedbackGenerator::pressedUp(lightmorph::Point location) {
    play(Feedback::PressedUp{}, location);
}

void ClickFeedbackGenerator::userInteractionStarted() {
    activate();
}

void ClickFeedbackGenerator::userInteractionStarted(lightmorph::Point) {
    activate();
}

void ClickFeedbackGenerator::userInteractionEnded() {
    if (isActive()) {
        deactivate();
    }
}

void ClickFeedbackGenerator::userInteractionEnded(lightmorph::Point) {
    userInteractionEnded();
}

void ClickFeedbackGenerator::userInteractionCancelled() {
    if (isActive()) {
        deactivate();
    }
}

void ClickFeedbackGenerator::userInteractionCancelled(lightmorph::Point) {
    userInteractionCancelled();
}
} // namespace morphglass
