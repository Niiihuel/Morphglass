//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"
#include <memory>

// Pictures that fade under the title and under a control that floats over them.
std::shared_ptr<morphglass::ViewController> makeScrollEdgesDemoController();
