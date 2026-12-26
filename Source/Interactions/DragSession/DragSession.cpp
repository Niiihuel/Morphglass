//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Interactions/DragSession/DragSession.h"
#include "Morphglass/Application/Window.h"

namespace morphglass {
std::optional<lightmorph::Point> DragSession::locationInView(const std::shared_ptr<View> &view) const {
    const auto window = window_.lock();
    return window ? window->convertPointToView(location_, view) : std::nullopt;
}
} // namespace morphglass
