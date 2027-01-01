//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Source/Views/Dock/DockBalloon.h"
#include "Source/Glass/GlassGroupView/GlassGroupView.h"
#include "Source/Glass/ViewGlass/ViewGlass.h"
#include <algorithm>
#include <numbers>

namespace morphglass::detail::dock {
glass::GlassShape arrowShape(const ArrowShape &arrow, ScreenEdge edge, lightmorph::Point tip) {
    // From the end of the arrow to the middle of the square.
    const double depth = arrow.side / std::numbers::sqrt2 - arrow.cornerRadius * (std::numbers::sqrt2 - 1);
    switch (edge) {
        case ScreenEdge::Left:
            tip.x += depth;
            break;
        case ScreenEdge::Right:
            tip.x -= depth;
            break;
        case ScreenEdge::Top:
            tip.y += depth;
            break;
        default:
            tip.y -= depth;
            break;
    }
    return {
        .rect = {tip.x - arrow.side / 2, tip.y - arrow.side / 2, arrow.side, arrow.side},
        .cornerRadius = arrow.cornerRadius,
        .cornerCurve = lightmorph::CornerCurve::Circular,
        .transform = lightmorph::Transform3D::rotation(std::numbers::pi / 4, 0, 0, 1)
    };
}

Balloon::Balloon(const ArrowShape &arrow, double cornerRadius)
    : arrow_(arrow), cornerRadius_(cornerRadius), glass_(std::make_shared<glass::GlassGroupView>()) {
    glass_->setSmoothness(arrow.joint);
}

void Balloon::install(const std::shared_ptr<View> &content) {
    content_ = content;
    addSubview(glass_);
    addSubview(content_);
}

void Balloon::pointTo(ScreenEdge edge, std::optional<lightmorph::Point> tip) {
    edge_ = edge;
    tip_ = tip;
    update();
}

void Balloon::layoutSubviews() {
    glass_->setFrame(bounds());
    content_->setFrame(bounds());
    update();
}

void Balloon::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    update();
}

void Balloon::update() {
    const auto size = bounds().size;
    glass_->setResolvedGlass(glass::ViewGlass{}.resolve(size, traitCollection()));
    std::vector<glass::GlassShape> shapes{
        {.rect = bounds(), .cornerRadius = std::min({cornerRadius_, size.width / 2, size.height / 2})}
    };
    if (tip_) {
        shapes.push_back(arrowShape(arrow_, edge_, *tip_));
    }
    glass_->setShapes(std::move(shapes));
}
} // namespace morphglass::detail::dock
