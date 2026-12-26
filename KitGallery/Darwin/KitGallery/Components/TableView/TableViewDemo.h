//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"

// A table of each style: contacts with an index, and lists whose rows are edited, moved and swiped.
std::shared_ptr<morphglass::ViewController> makeTableViewDemoController();
