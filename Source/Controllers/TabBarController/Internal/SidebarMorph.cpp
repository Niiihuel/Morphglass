//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Controllers/TabBarController/Internal/SidebarMorph.h"
#include "Source/Animation/Morph/MorphAnimationSettings/MorphAnimationSettings.h"
#include "Source/Views/VisualEffectView/SidebarMaterial.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace uiui::detail {
namespace {
// The turn between the two parts, and the springs of an opening's and of a closing's.
constexpr double turnDelay = 0.1;
constexpr double firstResponse = 0.2;
constexpr double openingResponse = 0.4;
constexpr double openingDamping = 0.9;
constexpr double closingResponse = 0.45;

ipr::Rect mix(const ipr::Rect &from, const ipr::Rect &to, double fraction) {
    return {
        std::lerp(from.origin.x, to.origin.x, fraction),
        std::lerp(from.origin.y, to.origin.y, fraction),
        std::max(0.0, std::lerp(from.size.width, to.size.width, fraction)),
        std::max(0.0, std::lerp(from.size.height, to.size.height, fraction))
    };
}
} // namespace

SidebarMorph::SidebarMorph()
    : glass_(std::make_shared<glass::GlassGroupView>()), material_(makeSidebarMaterial()) {
    setUserInteractionEnabled(false);
    layer()->setName("SidebarMorph");
    contents_.layer()->setClipToBounds(true);
    contents_.layer()->setCornerCurve(ipr::CornerCurve::Continuous);
}

void SidebarMorph::start(End bar, End sidebar, bool opens, std::function<void()> completion) {
    if (!glass_->superview()) {
        addSubview(glass_);
        addSubview(material_);
        layer()->addSublayer(contents_.layer());
        across_.snap(opens ? 0 : 1);
        down_.snap(opens ? 0 : 1);
    }
    bar_ = std::move(bar);
    sidebar_ = std::move(sidebar);
    opens_ = opens;
    delay_ = turnDelay;
    completion_ = std::move(completion);
    (opens ? across_ : down_).retarget(opens ? 1 : 0, firstResponse, 1);
    time_.reset();
    update();
    setNeedsAnimationUpdate();
}

bool SidebarMorph::advanceAnimations(double timestamp) {
    double elapsed = time_ ? std::max(0.0, timestamp - *time_) : 0;
    time_ = timestamp;
    constexpr auto tolerance = SpringTolerance::standard();
    bool moves = (opens_ ? across_ : down_).advance(elapsed, tolerance);
    auto &second = opens_ ? down_ : across_;
    if (delay_ > 0) {
        delay_ -= elapsed;
        elapsed = std::max(0.0, -delay_);
        if (delay_ <= 0) {
            second.retarget(
                opens_ ? 1 : 0, opens_ ? openingResponse : closingResponse, opens_ ? openingDamping : 1
            );
        }
    }
    moves = second.advance(elapsed, tolerance) || moves || delay_ > 0;
    update();
    if (moves) {
        return true;
    }
    contents_.clearContents();
    const auto lifetime = shared_from_this();
    if (const auto completion = std::exchange(completion_, nullptr)) {
        completion();
    }
    return false;
}

void SidebarMorph::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    if (completion_) {
        update();
    }
}

void SidebarMorph::update() {
    const double across = across_.value();
    const double down = down_.value();
    const ipr::Rect turn{
        sidebar_.frame.origin.x, bar_.frame.origin.y, sidebar_.frame.size.width, bar_.frame.size.height
    };
    const auto frame = mix(mix(bar_.frame, turn, across), sidebar_.frame, down);
    const double radius = std::clamp(
        std::lerp(bar_.cornerRadius, sidebar_.cornerRadius, down),
        0.0,
        std::min(frame.size.width, frame.size.height) / 2
    );
    const auto &traits = traitCollection();
    glass_->setShapes({{frame, radius}});
    glass_->setResolvedGlass(
        glass::GlassMaterialProvider::resolve(
            {glass::GlassVariant::Regular,
             frame.size,
             traits.userInterfaceStyle,
             std::nullopt,
             traits.displayScale}
        )
    );
    // One gives way to the other as it grows.
    const double flat = sidebar_.isFlat ? std::clamp(down, 0.0, 1.0) : 0;
    glass_->setAlpha(1 - flat);
    material_->setAlpha(flat);
    material_->setFrame(frame);
    material_->setContinuousCornerRadius(radius);
    contents_.layer()->setCornerRadius(radius);
    const auto content = [](int identifier, const End &end, double progress) {
        const auto size = end.frame.size;
        return morph::MorphDestination{
            identifier, {end.content->outermostLayer(), {0, 0, size.width, size.height}, true}, size, progress
        };
    };
    contents_.update(
        frame.size,
        {frame.origin.x + frame.size.width / 2, frame.origin.y + frame.size.height / 2},
        {1, 1},
        morph::MorphingAxis::Width,
        {content(0, bar_, 1 - across), content(1, sidebar_, down)},
        morph::MorphAnimationSettings{}.crossfadeBlur
    );
}
} // namespace uiui::detail
