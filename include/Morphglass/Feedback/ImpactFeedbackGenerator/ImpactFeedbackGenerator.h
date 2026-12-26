//
//  Created by ktiays on 2026/10/6.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Feedback/FeedbackGenerator/FeedbackGenerator.h"

namespace morphglass {
// Haptic feedback generator for a physical impact, such as a view snapping into place.
class ImpactFeedbackGenerator : public FeedbackGenerator {
    public:
    // A generator that plays for `view` and is added to it as an interaction.
    static std::shared_ptr<ImpactFeedbackGenerator>
    create(ImpactFeedbackStyle style, const std::shared_ptr<View> &view);

    // Creates a generator with no view, defaulting to the medium impact style.
    explicit ImpactFeedbackGenerator(ImpactFeedbackStyle style = ImpactFeedbackStyle::Medium);

    ImpactFeedbackStyle style() const {
        return style_;
    }

    FeedbackGeneratorConfiguration configuration() const override {
        return {FeedbackGeneratorConfiguration::Impact{style_}};
    }

    // An impact at full intensity.
    void impactOccurred();

    void impactOccurred(lightmorph::Point location);

    // The intensity is clamped to [0, 1].
    void impactOccurred(double intensity);

    void impactOccurred(double intensity, lightmorph::Point location);

    private:
    void impactOccurred(double intensity, std::optional<lightmorph::Point> location);

    ImpactFeedbackStyle style_;
};
} // namespace morphglass
