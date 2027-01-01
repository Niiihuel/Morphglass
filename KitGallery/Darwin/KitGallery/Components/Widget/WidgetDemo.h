//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"
#include <memory>

// The widgets of a desktop: a clock, a month and one with a button, which are moved, sized and edited.
std::shared_ptr<morphglass::ViewController> makeWidgetDemo();
