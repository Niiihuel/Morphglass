//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryListPage.h"

// Switches between an empty screen, a loading one and a search with no results.
std::shared_ptr<morphglass::ViewController> makeContentUnavailableDemoController();
