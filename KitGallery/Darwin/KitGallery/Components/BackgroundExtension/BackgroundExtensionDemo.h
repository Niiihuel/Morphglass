//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"
#include <memory>

// A picture that goes on under the sidebar and the bar.
std::shared_ptr<morphglass::ViewController> makeBackgroundExtensionDemoController();
