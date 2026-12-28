//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <SDL3/SDL_video.h>
#include <functional>

namespace morphglass::detail {
// Connects FilePicker to the system's dialogs, over a window. `perform` runs what a choice leads to, on the
// thread of the window; one that comes after the connection ends is dropped.
void connectFileDialogs(SDL_Window *window, std::function<void(const std::function<void()> &)> perform);

void disconnectFileDialogs();
} // namespace morphglass::detail
