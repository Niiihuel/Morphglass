//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Animation/PropertyAnimator.h"
#include "Morphglass/Interactions/KeyframeAnimator/KeyframeAnimator.h"
#include "Morphglass/Interactions/PhaseAnimator/PhaseAnimator.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include <iostream>
#include <vector>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

struct Fixture : ComponentScene {
    std::shared_ptr<View> view = std::make_shared<View>();

    Fixture() {
        view->setFrame({0, 0, 50, 50});
        view->setAlpha(0);
        root->view()->addSubview(view);
        advance();
    }

    void expect(double alpha, const std::string &message, double tolerance = 0.03) const {
        require(near(view->alpha(), alpha, tolerance), message + ": " + std::to_string(view->alpha()));
    }
};

void animations() {
    require(near(Animation::linear(2).progress(0.5), 0.25), "A line is not straight");
    require(near(Animation::easeInOut(1).progress(0.25), 0.129), "The curve is another");
    // The curve of UIKit's default.
    require(
        near(Animation(CubicTimingCurve{0.25, 0.1, 0.25, 1}, 1).progress(0.5), 0.802),
        "Control points are lost"
    );
    require(Animation::bouncy(0.5).settlingDuration() > 0.5, "A spring does not settle after its duration");
    require(near(Animation::linear(2).speed(4).duration(), 0.5), "Speed does not shorten it");
    require(
        near(Animation::snappy(1).speed(2).spring()->duration(), 0.5), "Speed does not change the spring"
    );
    require(near(Animation::linear(1).delay(0.5).speed(2).delay(), 0.25), "Speed does not change the delay");
    bool refused = false;
    try {
        (void)Animation::linear(1).speed(0);
    } catch (const std::invalid_argument &) {
        refused = true;
    }
    require(refused, "An animation stands still");

    Fixture f;
    bool ended = false;
    Animation::linear(1).delay(0.5).perform([&] { f.view->setAlpha(1); }, [&](bool) { ended = true; });
    f.advance(0.5);
    f.expect(0, "It does not wait");
    f.advance(0.5);
    f.expect(0.5, "It is not at half way");
    f.advance(0.6);
    require(ended, "It does not end");
    Animation::linear(0.5).repeated(0).perform([&] { f.view->setAlpha(0); });
    f.advance(0.75);
    f.expect(0.5, "It does not come back", 0.05);
}

void keyframes() {
    Fixture f;
    const auto options = AnimationOptions(AnimationCurve::Linear);
    const auto play = [&](KeyframeCalculationMode mode) {
        f.view->setAlpha(0);
        f.view->setCenter({0, 0});
        return View::animateKeyframes(1, 0, options, mode, [&] {
            View::addKeyframe(0, 0.25, [&] { f.view->setAlpha(1); });
            View::addKeyframe(0.5, 0.5, [&] { f.view->setAlpha(0.5); });
            f.view->setCenter({100, 0});
        });
    };
    play(KeyframeCalculationMode::Linear);
    f.advance(0.125);
    f.expect(0.5, "The first keyframe is not at half way", 0.07);
    require(near(f.view->center().x, 12.5, 2), "What is outside of the keyframes does not take the whole");
    f.advance(0.25);
    f.expect(1, "The value does not rest between keyframes");
    f.advance(0.375);
    f.expect(0.75, "The second keyframe does not begin where the first ended", 0.07);
    f.advance(0.5);
    f.expect(0.5, "The last value does not stay", 1e-6);
    require(!f.view->hasPendingAnimations(), "The keyframes do not end");

    play(KeyframeCalculationMode::Discrete);
    f.advance(0.05);
    f.expect(1, "A discrete value is not shown at once", 1e-6);
    f.advance(0.5);
    f.expect(0.5, "The second discrete value is not shown", 1e-6);
    f.advance(1);

    // A smooth curve goes through every value and past the highest one.
    f.view->setCenter({0, 0});
    View::animateKeyframes(1, 0, options, KeyframeCalculationMode::Cubic, [&] {
        View::addKeyframe(0, 0.5, [&] { f.view->setCenter({100, 0}); });
        View::addKeyframe(0.5, 0.25, [&] { f.view->setCenter({100, 0}); });
        View::addKeyframe(0.75, 0.25, [&] { f.view->setCenter({0, 0}); });
    });
    f.advance(0.5);
    require(near(f.view->center().x, 100, 3), "The curve misses a value");
    f.advance(0.125);
    require(f.view->center().x > 103, "The curve is not smooth");
    f.advance(1);

    bool refused = false;
    try {
        View::addKeyframe(0.8, 0.5, [] {});
    } catch (const std::invalid_argument &) {
        refused = true;
    }
    require(refused, "A keyframe goes past the end");
    View::addKeyframe(0, 1, [&] { f.view->setAlpha(0.3); });
    f.expect(0.3, "A keyframe on its own changes nothing", 1e-6);
}

void propertyAnimator() {
    Fixture f;
    std::vector<AnimatingPosition> ends;
    const auto animator = PropertyAnimator::create(Animation::linear(1), [&] { f.view->setAlpha(1); });
    animator->addCompletion([&](AnimatingPosition position) { ends.push_back(position); });
    require(
        animator->state() == AnimatingState::Inactive && f.view->alpha() == 0, "It plays before it starts"
    );
    animator->startAnimation();
    f.advance(0.25);
    f.expect(0.25, "It is not at a quarter");
    animator->pauseAnimation();
    f.advance(1);
    f.expect(0.25, "It moves while it is paused");
    require(!f.window->hasPendingAnimations(), "A paused animator asks for frames");
    animator->setFractionComplete(0.8);
    f.expect(0.8, "It does not go where it is moved", 1e-6);
    // Changes added half way take what is left.
    animator->addAnimations([&] { f.view->setCenter({125, 25}); });
    animator->startAnimation();
    f.advance(0.1);
    f.expect(0.9, "It does not go on from there");
    require(near(f.view->center().x, 75, 10), "What was added does not take the rest");
    animator->setReversed(true);
    f.advance(0.4);
    f.expect(0.5, "It does not turn back");
    f.advance(0.6);
    f.expect(0, "It does not go back to the start", 1e-6);
    require(f.view->center().x == 25, "What was added does not go back");
    require(ends == std::vector{AnimatingPosition::Start}, "It does not say where it ended");
    require(animator->state() == AnimatingState::Inactive, "It stays active");

    // A curve goes on at the point it has that progress.
    const auto curved = PropertyAnimator::create(Animation::easeIn(1), [&] { f.view->setAlpha(1); });
    curved->setFractionComplete(0.3153);
    f.expect(0.3153, "The progress is not linear while it is moved", 1e-6);
    curved->startAnimation();
    f.advance(0.45);
    require(curved->isRunning() && f.view->alpha() > 0.8, "It does not follow the curve");
    f.advance(0.1);
    require(!curved->isRunning() && f.view->alpha() == 1, "It takes longer than what was left");

    // Moved by hand and let go with a spring.
    const auto released =
        PropertyAnimator::create(Animation::linear(1), [&] { f.view->setCenter({225, 25}); });
    released->setFractionComplete(0.5);
    require(f.view->center().x == 125, "It is not at half way");
    released->continueAnimation(Animation::bouncy(0.4, 0.2));
    double furthest = 0;
    for (int frame = 0; frame < 120; ++frame) {
        f.advance();
        furthest = std::max(furthest, f.view->center().x);
    }
    require(furthest > 226 && f.view->center().x == 225, "The spring does not take it to the end");
}

void turns() {
    // Every angle can be animated and touched, whatever its cosine rounds to.
    Fixture f;
    for (int degrees = 0; degrees < 360; ++degrees) {
        const auto turn = lightmorph::Transform3D::rotation(degrees * 3.14159265358979 / 180, 0, 0, 1);
        View::animate(0.1, [&] { f.view->setTransform(turn); });
        f.view->setTransform(turn);
        require(f.view->convertPointToView({25, 25}, f.window).has_value(), "A turned view has no place");
    }
}

void endings() {
    Fixture f;
    int completions = 0;
    const auto start = [&] {
        f.view->setAlpha(0);
        auto animator = PropertyAnimator::run(
            Animation::linear(1), [&] { f.view->setAlpha(1); }, [&](AnimatingPosition) { ++completions; }
        );
        f.advance(0.5);
        return animator;
    };
    auto animator = start();
    animator->stopAnimation(true);
    f.advance(1);
    f.expect(0.5, "A stopped animator moves");
    require(
        completions == 0 && animator->state() == AnimatingState::Inactive, "It finishes without finishing"
    );
    animator = start();
    animator->stopAnimation(false);
    require(animator->state() == AnimatingState::Stopped, "It does not wait to be finished");
    animator->finishAnimation(AnimatingPosition::End);
    require(completions == 1 && f.view->alpha() == 1, "It does not finish at the end");
    animator = start();
    animator->setPausesOnCompletion(true);
    f.advance(1);
    require(
        completions == 1 && f.view->alpha() == 1 && animator->state() == AnimatingState::Active, "It ends"
    );
    animator->setReversed(true);
    animator->setPausesOnCompletion(false);
    animator->startAnimation();
    f.advance(1.1);
    require(completions == 2 && f.view->alpha() == 0, "It does not play back");

    // It plays on when nobody holds it, and one that is paused goes with its owner.
    start().reset();
    f.advance(1);
    require(completions == 3 && f.view->alpha() == 1, "It ends with its owner");
    animator = start();
    animator->pauseAnimation();
    const std::weak_ptr<PropertyAnimator> weak = animator;
    animator.reset();
    require(weak.expired() && !f.view->hasPendingAnimations(), "A paused animator is never let go");
    f.expect(0.5, "The view does not stay where it was");
    // Another animation of the same property takes its place.
    animator = start();
    View::animate(0.2, [&] { f.view->setAlpha(0.2); });
    require(completions == 4 && !animator->isRunning(), "It does not know that it was replaced");
    f.advance(0.5);
    f.expect(0.2, "The other animation does not end", 1e-6);

    // Numbers of a view that are left half way.
    const auto shape = ShapeView::create(Shape::circle());
    shape->setFrame({0, 0, 50, 50});
    f.root->view()->addSubview(shape);
    const auto trimming = View::animate(1, [&] { shape->setTrim(0, 0.2); });
    f.advance(0.5);
    trimming.cancel();
    f.advance(1);
}

void tracks() {
    auto track =
        KeyframeTrack(1).linear(2, 1).cubic(4, 1).cubic(3, 1).move(10).spring(0, 1.0, Spring::smooth(0.3));
    require(track.duration() == 4 && track.value(-1) == 1 && track.value(0.5) == 1.5, "The line is wrong");
    require(
        near(track.value(1), 2) && near(track.value(2), 4) && near(track.value(2.999), 3, 0.01),
        "Values are missed"
    );
    require(
        near(track.velocity(1.999), 0.5, 0.02) && near(track.velocity(2.001), 0.5, 0.02),
        "The curve has a corner"
    );
    require(
        near(track.value(3), 10, 0.01) && near(track.value(3.9), 0, 0.01) && track.value(9) == 0,
        "It does not jump"
    );
    require(track.startingFrom(5, 0).value(0) == 5, "It does not begin elsewhere");

    Fixture f;
    std::vector<double> shown;
    const auto animator = KeyframeAnimator::create(
        {KeyframeTrack(0).linear(1, 0.5), KeyframeTrack(0).linear(10, 1)},
        [&](View &, const std::vector<double> &values) { shown = values; }
    );
    f.view->addInteraction(animator);
    require(shown == std::vector<double>{0, 0}, "The first values are not shown");
    f.advance(1);
    require(shown[1] == 0, "It plays before it is triggered");
    animator->trigger();
    f.advance(0.75);
    require(shown[0] == 1 && near(shown[1], 7.5, 0.3), "The tracks do not play together");
    animator->trigger();
    f.advance(0.05);
    require(shown[1] > 7 && shown[1] < 8, "It jumps when it is triggered again");
    f.advance(1.1);
    require(!animator->isPlaying() && shown == std::vector<double>{1, 10}, "It does not end");
    require(!f.view->hasPendingAnimations(), "It asks for frames at rest");
}

void phases() {
    Fixture f;
    std::vector<size_t> shown;
    const auto content = [&](View &view, size_t phase) {
        shown.push_back(phase);
        view.setAlpha(phase * 0.5);
    };
    const auto animation = [](size_t) { return Animation::linear(0.2); };
    const auto animator = PhaseAnimator::create(3, content, animation);
    f.view->addInteraction(animator);
    f.advance(0.1);
    require(
        shown == std::vector<size_t>{0, 1} && f.view->alpha() > 0 && f.view->alpha() < 0.5,
        "It does not animate"
    );
    f.advance(0.55);
    require(shown == std::vector<size_t>{0, 1, 2, 0, 1}, "It does not go round");
    f.view->removeFromSuperview();
    f.advance(1);
    require(shown.size() == 5, "It plays out of the window");

    Fixture g;
    shown.clear();
    const auto once = PhaseAnimator::create(3, content, animation, false);
    g.view->addInteraction(once);
    g.advance(1);
    require(shown == std::vector<size_t>{0}, "It does not wait");
    once->trigger();
    g.advance(2);
    require(
        shown == std::vector<size_t>{0, 1, 2, 0} && once->phase() == 0, "It does not come back to the first"
    );
    require(!g.view->hasPendingAnimations(), "It asks for frames at rest");
}
} // namespace

// One of its views goes away half way.
void destroyedViews() {
    Fixture f;
    auto other = std::make_shared<View>();
    f.root->view()->addSubview(other);
    int endings = 0;
    bool finished = false;
    Animation::linear(1).perform(
        [&] {
            f.view->setAlpha(1);
            f.view->setCenter({200, 25});
            other->setCenter({100, 100});
        },
        [&](bool ended) {
            ++endings;
            finished = ended;
        }
    );
    f.advance(0.5);
    other->removeFromSuperview();
    other.reset();
    require(endings == 0, "A view that goes away ends the animation of the others");
    f.advance(0.25);
    f.expect(0.75, "The others stop");
    f.advance(0.5);
    f.expect(1, "They do not arrive");
    require(near(f.view->center().x, 200), "Nor where they move");
    require(endings == 1 && finished, "It does not end once, finished");

    // The last one ends it.
    endings = 0;
    auto last = std::make_shared<View>();
    f.root->view()->addSubview(last);
    Animation::linear(1).perform(
        [&] { last->setAlpha(0); },
        [&](bool ended) {
            ++endings;
            finished = ended;
        }
    );
    f.advance(0.25);
    last->removeFromSuperview();
    last.reset();
    require(endings == 1 && !finished, "An animation without views goes on");
}

// Lays its subview out from its bounds, which are the presented ones while they animate.
class Filled final : public View {
    public:
    std::shared_ptr<View> content = std::make_shared<View>();
    double margin = 10;

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        content->setFrame({margin, margin, size.width - 2 * margin, size.height - 2 * margin});
    }
};

// The content is animated in the block, and laid out again in every frame.
void laidOutWhileAnimating() {
    for (const bool keyframes : {false, true}) {
        Fixture f;
        const auto box = std::make_shared<Filled>();
        box->addSubview(box->content);
        box->setFrame({0, 0, 100, 100});
        f.root->view()->addSubview(box);
        f.advance();
        const auto widen = [&](double width) {
            box->setFrame({0, 0, width, 100});
            box->layoutIfNeeded();
        };
        if (keyframes) {
            View::animateKeyframes(1, 0, {}, KeyframeCalculationMode::Linear, [&] {
                View::addKeyframe(0, 1, [&] { widen(300); });
            });
        } else {
            // One beside the other.
            View::animate(1, [&] { widen(500); });
            f.advance(0.01);
            View::animate(1, [&] { widen(300); });
        }
        for (int step = 0; step < 5; ++step) {
            f.advance(0.1);
            const double width = box->bounds().size.width;
            require(width > 100 && width < 400, "The box does not animate: " + std::to_string(width));
            require(
                near(box->content->bounds().size.width, width - 20) &&
                    near(box->content->center().x, width / 2),
                "The content moves twice: " + std::to_string(box->content->bounds().size.width) + " in " +
                    std::to_string(width)
            );
        }
        // What the layout says at the end counts.
        box->margin = 20;
        box->setNeedsLayout();
        f.advance(2);
        require(
            near(box->content->bounds().size.width, 260),
            "It does not end where it is laid out: " + std::to_string(box->content->bounds().size.width)
        );
        // Nothing of the animation is left.
        box->setFrame({0, 0, 200, 100});
        f.advance();
        require(near(box->content->bounds().size.width, 160), "It keeps where it was going");
    }
}

int main() {
    try {
        animations();
        keyframes();
        propertyAnimator();
        turns();
        endings();
        tracks();
        phases();
        destroyedViews();
        laidOutWhileAnimating();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
