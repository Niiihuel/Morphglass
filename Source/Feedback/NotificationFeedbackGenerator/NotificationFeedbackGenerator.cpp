//
//  Created by ktiays on 2026/10/6.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Feedback/NotificationFeedbackGenerator/NotificationFeedbackGenerator.h"

namespace morphglass {
std::shared_ptr<NotificationFeedbackGenerator>
NotificationFeedbackGenerator::create(const std::shared_ptr<View> &view) {
    auto generator = std::make_shared<NotificationFeedbackGenerator>();
    addToView(generator, view);
    return generator;
}

void NotificationFeedbackGenerator::notificationOccurred(NotificationFeedbackType type) {
    play(Feedback::Notification{type}, std::nullopt);
}

void NotificationFeedbackGenerator::notificationOccurred(
    NotificationFeedbackType type, lightmorph::Point location
) {
    play(Feedback::Notification{type}, location);
}
} // namespace morphglass
