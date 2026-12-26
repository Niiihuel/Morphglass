//
//  Created by ktiays on 2026/9/21.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once
#include "Scene/Layer.h"
#include <deque>
#include <optional>

namespace morphglass {
// Explicit position sampling with independently configurable motion filters.
class VelocityIntegrator {
    public:
    struct Configuration {
        size_t maximumSampleCount = 20;
        double hysteresisTimeInterval = 0.05;
        double positionSmoothing = 1;
        double velocitySmoothing = 1;
        double accelerationSmoothing = 1;
        bool directionlessAcceleration = false;
        bool useSampleWindowForDifferentiation = true;
    };

    VelocityIntegrator();

    explicit VelocityIntegrator(Configuration configuration);

    struct Sample {
        lightmorph::Point velocity;
        lightmorph::Point acceleration;
    };

    Sample sample(lightmorph::Point position, double timestamp);

    void reset();

    bool hasVelocity() const;

    lightmorph::Point position() const;

    lightmorph::Point offset() const;

    size_t sampleCount() const {
        return samples_.size();
    }

    private:
    struct Entry {
        double timestamp;
        lightmorph::Point position;
        lightmorph::Point displacement;
        Sample motion;
    };

    Configuration configuration_;
    std::deque<Entry> samples_;
    std::optional<lightmorph::Point> positionFilter_;
    std::optional<lightmorph::Point> velocityFilter_;
    std::optional<lightmorph::Point> accelerationFilter_;
};
} // namespace morphglass
