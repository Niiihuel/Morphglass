//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Interactions/DragSession/DragSession.h"
#include "UiUi/Application/Window.h"

namespace uiui {
std::optional<ipr::Point> DragSession::locationInView(const std::shared_ptr<View> &view) const {
    const auto window = window_.lock();
    return window ? window->convertPointToView(location_, view) : std::nullopt;
}
} // namespace uiui
