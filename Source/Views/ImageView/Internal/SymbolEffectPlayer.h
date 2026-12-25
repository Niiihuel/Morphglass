//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Scene/Layer.h"
#include "UiUi/Animation/SpringState.h"
#include "UiUi/Images/SymbolEffect.h"
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace uiui {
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
    void show(ipr::Layer &owner, const std::shared_ptr<const Image> &image, const Layout &layout);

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
        std::shared_ptr<ipr::Layer> layer;
        std::vector<std::shared_ptr<ipr::Layer>> parts;
        size_t fixed = 0;
    };

    struct Pose {
        double scale = 1;
        double angle = 0;
        // In heights of the view.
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

    double cycle(const Playing &playing) const;

    // How lit each part is while colors go through them.
    double partOpacity(const Playing &playing, size_t index, size_t count) const;

    void pose(const Playing &playing, Pose &pose) const;

    void apply();

    std::vector<Playing> playing_;
    std::optional<Replacement> replacement_;
    // 1 when the symbol is there, and the size it leaves to or comes from.
    SpringState presence_{1};
    double absentScale_ = 0.5;
    SpringState scale_{1};
    Completion presenceCompletion_;
    Completion scaleCompletion_;
    Drawing drawing_;
    ipr::Size size_;
    std::optional<double> timestamp_;
};
} // namespace detail
} // namespace uiui
