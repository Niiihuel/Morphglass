//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Source/Views/Widget/WidgetBadge.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/BlurEffect.h"

namespace morphglass::detail::widget {
namespace {
// Measured on macOS 27, where they are the same in the light and in the dark.
constexpr lightmorph::Color removeColor{0.867F, 0.867F, 0.867F, 0.85F};
constexpr lightmorph::Color removeLine{0, 0, 0, 0.5F};
constexpr lightmorph::Color addColor{0.188F, 0.82F, 0.345F, 1};
constexpr lightmorph::Color addLine{1, 1, 1, 0.85F};
constexpr double blurRadius = 8;
constexpr double shadowRadius = 1;
constexpr float shadowOpacity = 0.25F;

std::shared_ptr<View> bar(lightmorph::Rect frame, lightmorph::Color color) {
    const auto view = std::make_shared<View>();
    view->setUserInteractionEnabled(false);
    view->setBackgroundColor(Color(color));
    view->setFrame(frame);
    return view;
}
} // namespace

std::shared_ptr<Badge> Badge::create(Kind kind) {
    const auto badge = std::make_shared<Badge>();
    badge->install(kind);
    return badge;
}

void Badge::install(Kind kind) {
    const bool removes = kind == Kind::Remove;
    setAccessibilityLabel(Localization::text(removes ? "Remove" : "Add"));
    layer()->setCornerRadius(side / 2);
    layer()->setShadowOpacity(shadowOpacity);
    layer()->setShadowRadius(shadowRadius);
    layer()->setShadowOffset({0, 0});
    const auto plate = std::make_shared<View>();
    plate->setUserInteractionEnabled(false);
    plate->setClipsToBounds(true);
    plate->layer()->setCornerRadius(side / 2);
    plate->setFrame({0, 0, side, side});
    addSubview(plate);
    if (removes) {
        const auto blur = std::make_shared<VisualEffectView>(BlurEffect::effectWithBlurRadius(blurRadius));
        blur->setFrame(plate->bounds());
        plate->addSubview(blur);
    }
    plate->addSubview(bar(plate->bounds(), removes ? removeColor : addColor));
    if (removes) {
        plate->addSubview(bar({5.2, 9.7, 9.05, 1.3}, removeLine));
    } else {
        // The two lines do not darken each other where they cross.
        constexpr double length = 11.5;
        constexpr double width = 1.45;
        constexpr double start = (side - length) / 2;
        constexpr double middle = (side - width) / 2;
        plate->addSubview(bar({start, middle, length, width}, addLine));
        plate->addSubview(bar({middle, start, width, middle - start}, addLine));
        plate->addSubview(bar({middle, middle + width, width, middle - start}, addLine));
    }
}
} // namespace morphglass::detail::widget
