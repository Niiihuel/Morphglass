//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"
#include <memory>

// A player with every control, over a show of the gallery's photographs.
std::shared_ptr<morphglass::ViewController> makePlayerDemo();
