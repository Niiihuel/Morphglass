//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Events/FocusSystem/Internal/FocusLift.h"
#include "Source/Application/Internal/TelevisionMeasures.h"
#include "Morphglass/Animation/ViewAnimation/ViewAnimation.h"
#include "Morphglass/Views/CollectionView/CollectionViewCell.h"
#include "Morphglass/Views/View/View.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace morphglass::detail {
namespace {
constexpr double plateAlpha = 0.9;
constexpr double gainDuration = 0.12;
constexpr double lossDuration = 0.5;
constexpr double rowLossDuration = 0.2;
constexpr double rowPlateLossDuration = 0.06;

double curve(double fraction) {
    static const auto options = AnimationOptions().withTimingCurve({0.25, 0.1, 0.25, 1});
    return options.progress(fraction);
}

// Whether something else in `parent` than `view` takes the focus.
bool hasAnotherFocus(const View &parent, const View &view) {
    for (const auto &subview : parent.subviews()) {
        if (subview.get() == &view || subview->isHidden() || !subview->isUserInteractionEnabled()) {
            continue;
        }
        if ((subview->canBecomeFocused() && !view.isDescendantOfView(subview)) ||
            hasAnotherFocus(*subview, view)) {
            return true;
        }
    }
    return false;
}

} // namespace

std::optional<FocusEffect> rowFocusEffect(const View &view) {
    if (!isTelevision(view.traitCollection())) {
        return std::nullopt;
    }
    for (auto parent = view.superview(); parent; parent = parent->superview()) {
        if (const auto cell = std::dynamic_pointer_cast<CollectionViewCell>(parent)) {
            if (hasAnotherFocus(*cell, view)) {
                return std::nullopt;
            }
            auto effect = cell->focusEffect();
            if (effect) {
                effect->part = cell;
            }
            return effect;
        }
    }
    return std::nullopt;
}

// Behind all that the view draws, its background included.
class FocusLift::Plate final : public View {
    public:
    explicit Plate(std::weak_ptr<FocusLift> lift) : lift_(std::move(lift)) {
        setUserInteractionEnabled(false);
        layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        layer()->setShadowColor({0, 0, 0, 1});
        layer()->setShadowPathIsBounds(true);
    }

    protected:
    void updatePrivateSubviewGeometry(lightmorph::Rect) override {
        if (const auto lift = lift_.lock()) {
            lift->apply();
        }
    }

    // It goes outside of the view's shape.
    void updatePrivateSubviewClipping(const std::shared_ptr<lightmorph::Layer> &) override {}

    private:
    std::weak_ptr<FocusLift> lift_;
};

std::shared_ptr<FocusLift> FocusLift::begin(const std::shared_ptr<View> &view) {
    const auto effect = view->focusEffect();
    if (!effect) {
        return nullptr;
    }
    const auto host = effect->part ? effect->part : view;
    std::shared_ptr<FocusLift> lift;
    for (const auto &interaction : host->interactions()) {
        if (auto found = std::dynamic_pointer_cast<FocusLift>(interaction)) {
            lift = std::move(found);
        }
    }
    if (!lift) {
        lift = std::make_shared<FocusLift>();
        lift->plate_ = std::make_shared<Plate>(lift);
        host->addInteraction(lift);
        host->insertPrivateSubview(lift->plate_, 0);
    }
    lift->owner_ = view;
    lift->effect_ = *effect;
    // The view has it.
    lift->effect_.part = nullptr;
    lift->ending_ = false;
    // What a part comes closer with is not in it, unless the part is what the view is in.
    const bool holdsContent = !effect->part || view->isDescendantOfView(effect->part);
    lift->setTakesLightAppearance(holdsContent && effect->style != FocusStyle::Picture);
    lift->animateTo(lift->lifted(), gainDuration);
    return lift;
}

FocusLift::Amounts FocusLift::lifted() const {
    const auto host = view();
    const double shadow =
        host && host->inheritedTraitCollection_.userInterfaceStyle == UserInterfaceStyle::Dark ? 0.3 : 0.2;
    switch (effect_.style) {
        case FocusStyle::Control:
            return {4, 1, shadow, 16, 25};
        case FocusStyle::Row:
            return {4, 1, shadow, 15, 20};
        case FocusStyle::Card:
            return {20, 1, shadow, 30, 15};
        case FocusStyle::Picture:
            return {20, 0, shadow, 30, 15};
    }
    return {};
}

void FocusLift::setPressed(bool pressed) {
    if (ending_) {
        return;
    }
    auto target = lifted();
    if (pressed) {
        target.growth /= 4;
        target.shadowOpacity /= 2;
        target.shadowRadius /= 2;
        target.shadowOffset *= 0.4;
    }
    animateTo(target, gainDuration);
}

void FocusLift::end(bool animated) {
    const auto host = view();
    ending_ = true;
    if (!host) {
        return;
    }
    const auto lifetime = shared_from_this();
    setTakesLightAppearance(false);
    if (!animated || !host->window()) {
        leave();
        return;
    }
    animateTo({}, effect_.style == FocusStyle::Row ? rowLossDuration : lossDuration);
}

void FocusLift::animateTo(const Amounts &target, double duration) {
    from_ = shown_;
    target_ = target;
    duration_ = duration;
    start_.reset();
    setNeedsAnimationUpdate();
}

bool FocusLift::advanceAnimations(double timestamp) {
    if (duration_ <= 0) {
        return false;
    }
    start_ = start_.value_or(timestamp);
    const double fraction = std::clamp((timestamp - *start_) / duration_, 0.0, 1.0);
    const double progress = curve(fraction);
    const auto mix = [&](double Amounts::*value) {
        shown_.*value = std::lerp(from_.*value, target_.*value, progress);
    };
    mix(&Amounts::growth);
    mix(&Amounts::shadowOpacity);
    mix(&Amounts::shadowRadius);
    mix(&Amounts::shadowOffset);
    const double plateFraction = ending_ && effect_.style == FocusStyle::Row
                                     ? std::min(1.0, (timestamp - *start_) / rowPlateLossDuration)
                                     : fraction;
    shown_.plate = std::lerp(from_.plate, target_.plate, curve(plateFraction));
    if (fraction < 1) {
        apply();
        return true;
    }
    duration_ = 0;
    if (ending_) {
        leave();
    } else {
        apply();
    }
    return false;
}

void FocusLift::didMoveToWindow(const std::shared_ptr<Window> &, const std::shared_ptr<Window> &window) {
    if (!window && ending_) {
        leave();
    }
}

void FocusLift::apply() {
    const auto host = view();
    if (!host || !plate_) {
        return;
    }
    const auto owner = owner_.lock();
    if (const auto effect = owner ? owner->focusEffect() : std::nullopt) {
        effect_ = *effect;
        effect_.part = nullptr;
    }
    const auto &rect = effect_.rect;
    if (rect.size.width <= 0 || rect.size.height <= 0) {
        return;
    }
    // The content keeps its proportions. A plate that is not a picture's grows as much at the top as at the
    // sides, which in a wide row is more than the content does.
    const double scale = 1 + 2 * shown_.growth / rect.size.width;
    const bool even = effect_.style == FocusStyle::Card || effect_.style == FocusStyle::Picture;
    const double height = even ? rect.size.height : (rect.size.height + 2 * shown_.growth) / scale;
    const double radius = std::min({effect_.cornerRadius, rect.size.width / 2, rect.size.height / 2}) +
                          (even ? 0 : shown_.growth / scale);
    setTransformContribution(
        shown_.growth == 0 ? std::nullopt : std::optional(lightmorph::Transform3D::scale(scale, scale))
    );
    plate_->setBounds({0, 0, rect.size.width, height});
    plate_->setCenter({rect.origin.x + rect.size.width / 2, rect.origin.y + rect.size.height / 2});
    const auto &layer = plate_->layer();
    layer->setCornerRadius(std::min(radius, height / 2));
    layer->setShadowOpacity(static_cast<float>(shown_.shadowOpacity));
    layer->setShadowRadius(shown_.shadowRadius);
    layer->setShadowOffset({0, shown_.shadowOffset});
    plate_->setBackgroundColor(Color(1, 1, 1, static_cast<float>(plateAlpha * shown_.plate)));
}

void FocusLift::leave() {
    const auto host = view();
    if (!host) {
        return;
    }
    const auto lifetime = shared_from_this();
    if (const auto plate = std::exchange(plate_, nullptr)) {
        plate->removeFromSuperview();
    }
    host->removeInteraction(lifetime);
}

void FocusLift::setTakesLightAppearance(bool takes) {
    const auto host = view();
    if (host && host->takesLightAppearance_ != takes) {
        host->takesLightAppearance_ = takes;
        host->updateTraitCollection();
        if (const auto cell = std::dynamic_pointer_cast<CollectionViewCell>(host)) {
            cell->setNeedsUpdateConfiguration();
        }
    }
}
} // namespace morphglass::detail
