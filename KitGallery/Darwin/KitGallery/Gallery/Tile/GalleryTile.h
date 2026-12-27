//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"

// One gallery component in small, for the gallery's overview and for the website: the component itself on the
// ground that every tile shares, or its page of the gallery. It is laid out for 320 by 180 points and scales
// to its width. Nothing in it takes touches. A tile that has the window for itself also `presents` its alert,
// its menu or its sheet, which are the window's.
std::shared_ptr<morphglass::View> makeGalleryTile(size_t component, bool presents = false);
