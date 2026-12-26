//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Scene/Layer.h"
#include "Morphglass/Images/SymbolEffect.h"
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace morphglass {
class Image;

namespace detail {
class ImageContentLayout;

// Draws the image of an image view in layers of its own while effects move it.
class SymbolEffectPlayer {
    public:
    using Completion = std::function<void(bool finished)>;

    // Lays an image out as the image view would.
    using Layout = std::function<ImageContentLayout(const std::shared_ptr<const Image> &)>;

    ~SymbolEffectPlayer();

    void
    add(const SymbolEffect &effect, const SymbolEffectOptions &options, bool animated, Completion completion);

    // An effect that repeats ends the time it is playing.
    void remove(SymbolEffect::Kind kind, bool animated);

    void removeAll(bool animated);

    // The image shown now leaves while the next one that is shown comes.
    void
    replace(SymbolReplaceTransition transition, const SymbolEffectOptions &options, Completion completion);

    // Whether there is nothing left to draw but the image as it is.
    bool isIdle() const;

    // Shows the image in the layer of the view, which draws nothing itself meanwhile.
    void show(lightmorph::Layer &owner, const std::shared_ptr<const Image> &image, const Layout &layout);

    void removeLayers();

    // Whether it goes on.
    bool advance(double timestamp);

    private:
    struct Playing {
        SymbolEffect effect;
        SymbolEffectOptions options;
        // Zero repeats without end.
        unsigned count = 1;
        double time = 0;
        Completion completion;
    };

    struct Drawing {
        std::shared_ptr<lightmorph::Layer> layer;
        std::vector<std::shared_ptr<lightmorph::Layer>> parts;
        size_t fixed = 0;
    };

    // A value that goes to another one in a quarter of a second.
    struct Moving {
        double from = 1;
        double to = 1;
        double duration = 0;
        double time = 0;

        bool isRunning() const {
            return time < duration;
        }

        // How far it is with the timing of a size, and with that of an opacity.
        double value() const;

        double faded() const;

        void go(double target, double speed, bool animated);
    };

    struct Pose {
        double scale = 1;
        double angle = 0;
        // In sizes of the font.
        double x = 0;
        double y = 0;
        double opacity = 1;
    };

    struct Replacement {
        SymbolReplaceTransition transition;
        double speed;
        Drawing previous;
        double time = 0;
        Completion completion;
    };

    // One turn after another, without a rest between them.
    static bool turnsSteadily(const Playing &playing);

    // How long one time takes, without the rest after it.
    double cycle(const Playing &playing) const;

    // How long all of them take, once their number is known.
    double length(const Playing &playing) const;

    // The parts that colors go through.
    size_t partCount() const;

    // How lit each part is while colors go through them.
    double partOpacity(const Playing &playing, size_t index) const;

    void pose(const Playing &playing, Pose &pose) const;

    void apply();

    std::vector<Playing> playing_;
    std::optional<Replacement> replacement_;
    // 1 when the symbol is there, and the size it leaves to or comes from.
    Moving presence_;
    double absentScale_ = 1;
    Moving scale_;
    Completion presenceCompletion_;
    Completion scaleCompletion_;
    Drawing drawing_;
    lightmorph::Size size_;
    double fontSize_ = 0;
    std::optional<double> timestamp_;
};
} // namespace detail
} // namespace morphglass
