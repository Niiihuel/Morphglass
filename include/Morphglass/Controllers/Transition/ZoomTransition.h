//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Colors/Color.h"
#include "Scene/Layer.h"
#include <functional>
#include <memory>
#include <optional>

namespace morphglass {
class View;
class ViewController;

// Shows a controller by growing it from a view, such as its thumbnail, and puts it back there. While it is
// shown, a drag down or towards where the back button goes takes it along and lets it go.
struct ZoomTransition {
    // The view it grows from, asked for each transition: it goes back to the thumbnail of what it shows then.
    // Without one the transition is the usual.
    std::function<std::shared_ptr<View>(ViewController &zoomed)> sourceView;
    // Where what the source shows is in the controller's view, such as the picture in a page of black. The
    // two are seen in the same place all the way. Without it the source goes with the top of the page.
    std::function<std::optional<lightmorph::Rect>(ViewController &zoomed)> alignmentRect;
    // What covers the controller behind it, as opaque as the color is.
    Color dimmingColor = Color::black().withAlphaComponent(0.2);
    // Asked when a drag begins, at a point of the controller's view.
    std::function<bool(lightmorph::Point location)> interactiveDismissShouldBegin;
    // A drag takes it straight down, as wide as it is, and one to the side does nothing: for what covers the
    // screen as a sheet does, such as a player.
    bool dragsStraightDown = false;
};
} // namespace morphglass
