//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"
#include <memory>

// Buttons along the edges of a wallpaper and one in the bar, each with a popover that finds its side.
std::shared_ptr<morphglass::ViewController> makePopoverDemoController();
