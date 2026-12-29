//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"

std::shared_ptr<morphglass::ViewController> makeDeviceCardDemo();

// One of the gallery's pictures of devices: AirPods, Earbuds, Case or Headphones.
std::shared_ptr<morphglass::View> devicePicture(const std::string &name);
