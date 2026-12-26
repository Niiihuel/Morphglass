//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Morphglass/Views/View/View.h"
#include <algorithm>
#include <optional>

// Where a view is, for the changes that take it from the place of another one.
namespace morphglass::detail::placed {
struct Geometry {
    lightmorph::Point center;
    lightmorph::Size size;
};

// The place as the superview of another view has it.
inline std::optional<Geometry> converted(const Geometry &geometry, const View &from, const View &to) {
    const auto source = from.superview();
    const auto target = to.superview();
    const auto center = source && target ? source->convertPointToView(geometry.center, target) : std::nullopt;
    return center ? std::optional(Geometry{*center, geometry.size}) : std::nullopt;
}

inline Geometry shownGeometry(const View &view) {
    return {view.center(), view.bounds().size};
}

inline Geometry finalGeometry(const View &view) {
    return {ViewAnimationState::finalCenter(view), ViewAnimationState::finalBounds(view).size};
}

inline void place(View &view, const Geometry &geometry) {
    const auto origin = view.bounds().origin;
    view.setBounds(
        {origin.x, origin.y, std::max(0.0, geometry.size.width), std::max(0.0, geometry.size.height)}
    );
    view.setCenter(geometry.center);
    // What is in it has the same animations, all of them: with some it would not be as large as the view.
    view.layoutIfNeeded();
}

// `view`, whose place goes from `before` to `end` in animations of now, is seen to leave from `start`: their
// offsets already add to this one. What comes next animates it to `end`.
inline void beginAt(View &view, const Geometry &start, const Geometry &before, const Geometry &end) {
    // In a block without duration the view has the size that it goes by, for which it is laid out, and not
    // the one that it is seen with.
    View::animate(0, 0, AnimationOptions(AnimationCurve::Linear, 1, false, true, true), [&] {
        place(
            view,
            {{end.center.x + start.center.x - before.center.x,
              end.center.y + start.center.y - before.center.y},
             {end.size.width + start.size.width - before.size.width,
              end.size.height + start.size.height - before.size.height}}
        );
    });
}
} // namespace morphglass::detail::placed
