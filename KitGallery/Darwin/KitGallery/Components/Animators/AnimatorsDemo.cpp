//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Animators/AnimatorsDemo.h"
#include "Morphglass/Animation/PropertyAnimator.h"
#include "Morphglass/Interactions/KeyframeAnimator/KeyframeAnimator.h"
#include "Morphglass/Interactions/PhaseAnimator/PhaseAnimator.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Morphglass/Views/Slider/Slider.h"
#include <numbers>

using namespace morphglass;

namespace {
constexpr double pi = std::numbers::pi;

// Keeps a view in its middle, or at its leading edge, whatever its transform is.
class Stage final : public View {
    public:
    void create(std::shared_ptr<View> actor, lightmorph::Size size, bool leading = false) {
        actor_ = std::move(actor);
        size_ = size;
        leading_ = leading;
        addSubview(actor_);
    }

    const std::shared_ptr<View> &actor() const {
        return actor_;
    }

    // From one edge to the other.
    double travel() const {
        return bounds().size.width - size_.width - 32;
    }

    protected:
    void layoutSubviews() override {
        const auto size = bounds().size;
        actor_->setBounds({0, 0, size_.width, size_.height});
        actor_->setCenter({leading_ ? 16 + size_.width / 2 : size.width / 2, size.height / 2});
    }

    private:
    std::shared_ptr<View> actor_;
    lightmorph::Size size_;
    bool leading_ = false;
};

std::shared_ptr<Stage> stage(std::shared_ptr<View> actor, double size, bool leading = false) {
    auto result = std::make_shared<Stage>();
    result->create(std::move(actor), {size, size}, leading);
    return result;
}

std::shared_ptr<View> tile(Color color) {
    auto view = std::make_shared<View>();
    view->setBackgroundColor(std::move(color));
    view->layer()->setCornerRadii(lightmorph::CornerRadii{12, 12, 12, 12});
    return view;
}

std::shared_ptr<ImageView> symbol(const char *name) {
    auto view =
        std::make_shared<ImageView>(Image::systemNamed(name, ImageSymbolConfiguration::withPointSize(48)));
    view->setContentGravity(lightmorph::ContentGravity::Center);
    return view;
}

lightmorph::Transform3D placed(double x, double y, double angle, double scale = 1) {
    return lightmorph::Transform3D::scale(scale, scale)
        .concatenated(lightmorph::Transform3D::rotation(angle, 0, 0, 1))
        .concatenated(lightmorph::Transform3D::translation(x, y));
}

// An animation that the slider and the buttons share.
struct Scrubbed {
    std::shared_ptr<Stage> stage = ::stage(tile(Color::systemBlue()), 56, true);
    std::shared_ptr<PropertyAnimator> animator;

    PropertyAnimator &active() {
        if (!animator || animator->state() != AnimatingState::Active) {
            const bool reversed = animator && animator->isReversed();
            const auto actor = stage->actor();
            actor->setTransform({});
            actor->setBackgroundColor(Color::systemBlue());
            animator = PropertyAnimator::create(Animation::easeInOut(1.5), [stage = stage] {
                stage->actor()->setTransform(placed(stage->travel(), 0, pi * 0.999));
                stage->actor()->setBackgroundColor(Color::systemPink());
            });
            // It can always be moved back.
            animator->setPausesOnCompletion(true);
            animator->setReversed(reversed);
        }
        return *animator;
    }
};
} // namespace

std::vector<GallerySection> animatorsDemoSections() {
    const auto scrubbed = std::make_shared<Scrubbed>();
    auto slider = std::make_shared<Slider>();
    slider->addAction(
        [scrubbed](const std::shared_ptr<Control> &sender) {
            scrubbed->active().setFractionComplete(std::static_pointer_cast<Slider>(sender)->value());
        },
        ControlEvent::ValueChanged
    );

    const auto square = stage(tile(Color::systemOrange()), 40);
    const auto goRound = [square](KeyframeCalculationMode mode) {
        View::animateKeyframes(2, 0, AnimationOptions(AnimationCurve::EaseInOut), mode, [square] {
            constexpr double x = 90;
            constexpr double y = 32;
            const lightmorph::Point corners[] = {{x, -y}, {x, y}, {-x, y}, {-x, -y}, {0, 0}};
            for (int corner = 0; corner < 5; ++corner) {
                View::addKeyframe(corner * 0.2, 0.2, [&] {
                    square->actor()->setTransform(
                        placed(corners[corner].x, corners[corner].y, (corner + 1) * pi * 2 / 5)
                    );
                });
            }
        });
    };

    const auto heart = stage(symbol("heart.fill"), 64);
    // Its height, its scale and its turn, each on its own track.
    const auto reaction = KeyframeAnimator::create(
        {KeyframeTrack(0)
             .linear(0, 0.1)
             .spring(14, 0.15, Spring::bouncy())
             .spring(-42, 0.45, Spring::bouncy())
             .spring(0, {}, Spring::bouncy(0.5, 0.15)),
         KeyframeTrack(1).cubic(0.85, 0.25).cubic(1.35, 0.3).cubic(0.9, 0.25).spring(1),
         KeyframeTrack(0)
             .cubic(0, 0.25)
             .cubic(-0.35, 0.12)
             .cubic(0.35, 0.14)
             .cubic(-0.2, 0.12)
             .cubic(0, 0.12)},
        [](View &view, const std::vector<double> &values) {
            view.setTransform(placed(0, values[0], values[2], values[1]));
        }
    );
    heart->actor()->addInteraction(reaction);

    const auto bell = stage(symbol("bell.fill"), 64);
    bell->actor()->addInteraction(
        PhaseAnimator::create(
            4,
            [](View &view, size_t phase) {
                constexpr double turns[] = {0, -0.3, 0.3, 0};
                constexpr double scales[] = {1, 1.2, 1.2, 1};
                view.setTransform(placed(0, 0, turns[phase], scales[phase]));
                view.setAlpha(phase == 3 ? 0.4 : 1);
            },
            [](size_t phase) { return phase == 3 ? Animation::easeInOut(0.7) : Animation::snappy(0.35, 0.2); }
        )
    );
    return {
        {"Property Animator",
         {GalleryRow::card(scrubbed->stage, 96),
          GalleryRow::sample(slider, 52),
          GalleryRow::action(
              "Play or Pause",
              [scrubbed] {
                  auto &animator = scrubbed->active();
                  animator.isRunning() ? animator.pauseAnimation() : animator.startAnimation();
              }
          ),
          GalleryRow::action(
              "Turn Back",
              [scrubbed] {
                  auto &animator = scrubbed->active();
                  animator.setReversed(!animator.isReversed());
                  animator.startAnimation();
              }
          )},
         "The slider moves the animation by hand, and it goes on from where it was left."},
        {"Keyframes",
         {GalleryRow::card(square, 140),
          GalleryRow::action("Go Round", [goRound] { goRound(KeyframeCalculationMode::Linear); }),
          GalleryRow::action("Go Round on a Curve", [goRound] { goRound(KeyframeCalculationMode::Cubic); })},
         ""},
        {"Keyframe Animator",
         {GalleryRow::card(heart, 150), GalleryRow::action("React", [reaction] { reaction->trigger(); })},
         "Height, scale and turn have keyframes of their own."},
        {"Phase Animator",
         {GalleryRow::card(bell, 110)},
         "Each phase begins when the animation of the last one ends."}
    };
}
