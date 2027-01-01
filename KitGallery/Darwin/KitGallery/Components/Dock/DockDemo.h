//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"
#include <memory>

// The Dock of a desktop: it grows, hides, goes to a side, and its items do what an app's would.
std::shared_ptr<morphglass::ViewController> makeDockDemo();
