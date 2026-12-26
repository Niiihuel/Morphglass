//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Animation/Animation.h"
#include "Morphglass/Interactions/Interaction.h"
#include <functional>
#include <memory>
#include <optional>

namespace morphglass {
class ScrollView;

// Changes its view as it comes into a scroll view and leaves it.
class ScrollTransitionInteraction final : public Interaction {
    public:
    enum class Axis { Horizontal, Vertical };

    // The phase is 0 while the view is seen, down to -1 when it is gone past the top or the leading edge and
    // up to 1 past the others. It should change how the view looks, as its transform or its alpha, but not
    // its place.
    using Content = std::function<void(View &view, double phase)>;

    // The phase follows the scrolling, in the curve.
    static std::shared_ptr<ScrollTransitionInteraction> interactive(
        Content content, Axis axis = Axis::Vertical, AnimationCurve curve = AnimationCurve::EaseInOut
    );

    // The phase goes at once to -1, 0 or 1, animated, when this part of the view is seen.
    static std::shared_ptr<ScrollTransitionInteraction>
    animated(Content content, Axis axis = Axis::Vertical, Animation animation = {}, double threshold = 0.5);

    ~ScrollTransitionInteraction() override;

    double phase() const {
        return phase_.value_or(0);
    }

    void didMoveToView(const std::shared_ptr<View> &view) override;

    protected:
    void didMoveToWindow(
        const std::shared_ptr<Window> &oldWindow, const std::shared_ptr<Window> &newWindow
    ) override;

    bool advanceAnimations(double timestamp) override;

    private:
    class Observer;

    ScrollTransitionInteraction(Content content, Axis axis);

    void observe(const std::shared_ptr<ScrollView> &scrollView);

    void update();

    // The part of the view that is seen, and the side it leaves by.
    std::pair<double, double>
    visibility(const View &view, const std::shared_ptr<ScrollView> &scrollView) const;

    Content content_;
    Axis axis_;
    AnimationCurve curve_ = AnimationCurve::EaseInOut;
    std::optional<Animation> animation_;
    double threshold_ = 0.5;
    std::optional<double> phase_;
    std::weak_ptr<ScrollView> scrollView_;
    std::shared_ptr<Observer> observer_;
};
} // namespace morphglass
