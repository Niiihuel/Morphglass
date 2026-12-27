//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryListPage.h"

std::vector<GallerySection> deviceCardDemoSections();

// One of the gallery's pictures of devices: AirPods, Earbuds, Case or Headphones.
std::shared_ptr<morphglass::View> devicePicture(const std::string &name);
