//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Scene/PortalLayer.h"
#include "Morphglass/Views/View/View.h"
#include <memory>
#include <optional>

namespace morphglass {
namespace detail::glass {
class GlassGroupView;
}

// The loupe that text fields show while a finger moves the insertion point, over any view. Begin it when a
// gesture does, move it as its location changes and invalidate it at the end. Points and rectangles are in
// the view's coordinates.
class TextLoupeSession final {
    public:
    // The loupe comes out of the point as a caret's line. Null for a view without a window.
    static std::shared_ptr<TextLoupeSession>
    begin(lightmorph::Point point, const std::shared_ptr<View> &view);

    TextLoupeSession(const TextLoupeSession &) = delete;

    TextLoupeSession &operator=(const TextLoupeSession &) = delete;

    // The loupe goes with its session.
    ~TextLoupeSession();

    // Shows what is around the point, or around the caret when it tracks it, and stays above either, or
    // below where there is no room. A caret keeps the loupe at the height of its line.
    void moveTo(
        lightmorph::Point point,
        std::optional<lightmorph::Rect> caretRect = std::nullopt,
        bool trackingCaret = false
    );

    // The loupe goes back to where it was looking. Further moves do nothing.
    void invalidate();

    private:
    TextLoupeSession() = default;

    void resize(lightmorph::Size size);

    std::weak_ptr<View> view_;
    // The glass is over what the loupe shows, whose shape it takes, and bends it at the rim.
    std::shared_ptr<View> loupe_;
    std::shared_ptr<detail::glass::GlassGroupView> glass_;
    // The middle of the loupe, which stays in the middle as it grows.
    std::shared_ptr<View> middle_;
    std::shared_ptr<lightmorph::PortalLayer> portal_;
    // The middle of what it shows, in the window.
    lightmorph::Point focus_;
};
} // namespace morphglass
