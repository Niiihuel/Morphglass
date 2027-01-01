//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include <memory>
#include <optional>

namespace morphglass::detail::glass {
class GlassGroupView;
struct GlassShape;
} // namespace morphglass::detail::glass

namespace morphglass::detail::dock {
// Measured on macOS 27: the arrow is the corner of a square that is turned, joined to the glass.
struct ArrowShape {
    double length = 0;
    double side = 0;
    double cornerRadius = 0;
    double joint = 0;
};

inline constexpr ArrowShape labelArrow{7, 14, 2.5, 5};
inline constexpr ArrowShape panelArrow{10, 20, 4.5, 9};

// The square for an arrow whose end is at `tip`, and that points to `edge`.
glass::GlassShape arrowShape(const ArrowShape &arrow, ScreenEdge edge, lightmorph::Point tip);

// A color for the light style and one for the dark.
inline Color shade(Color light, Color dark) {
    return Color::dynamic([light, dark](const TraitCollection &traits) {
        return traits.userInterfaceStyle == UserInterfaceStyle::Dark ? dark : light;
    });
}

// Glass with an arrow in one piece. Its bounds are those of the glass without it.
class Balloon final : public View {
    public:
    Balloon(const ArrowShape &arrow, double cornerRadius);

    void install(const std::shared_ptr<View> &content);

    // In its coordinates; without a tip it has no arrow.
    void pointTo(ScreenEdge edge, std::optional<lightmorph::Point> tip);

    protected:
    void layoutSubviews() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    private:
    void update();

    ArrowShape arrow_;
    double cornerRadius_;
    ScreenEdge edge_ = ScreenEdge::Bottom;
    std::optional<lightmorph::Point> tip_;
    std::shared_ptr<glass::GlassGroupView> glass_;
    std::shared_ptr<View> content_;
};
} // namespace morphglass::detail::dock
