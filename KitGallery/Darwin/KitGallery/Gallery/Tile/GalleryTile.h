//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"

// One gallery component in small, for the gallery's overview and for the website: the component itself, or a
// drawing of what it does, on the ground that every tile shares. It is laid out for 320 by 180 points and
// scales to its width. Nothing in it takes touches.
std::shared_ptr<morphglass::View> makeGalleryTile(size_t component);
