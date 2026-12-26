//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"

// A list to pull down, which takes two seconds to refresh.
std::shared_ptr<morphglass::ViewController> makeRefreshControlDemo(std::string title);
