//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"

// The page of one gallery component, titled with its name. Most are a stage with the component alone in the
// middle (`makeGalleryStage`); the ones that take a whole page, such as Navigation, have one of their own.
std::shared_ptr<morphglass::ViewController> makeGalleryPage(size_t component);
