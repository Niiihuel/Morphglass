//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"
#include <memory>

// An island that recognizes a face, and how one is learned.
std::shared_ptr<morphglass::ViewController> makeFaceScanDemo();
