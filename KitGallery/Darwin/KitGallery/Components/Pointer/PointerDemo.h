//
//  Created by ktiays on 2026/11/14.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"

// What the pointer becomes over views with each effect, over text, and over the regions of one view. A switch
// asks the host for Morphglass's drawn pointer, which is off by default.
std::shared_ptr<morphglass::ViewController> makePointerDemo();
