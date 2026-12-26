//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <memory>

namespace morphglass {
class ViewController;
} // namespace morphglass

std::shared_ptr<morphglass::ViewController> makeInteractionsDemo();
