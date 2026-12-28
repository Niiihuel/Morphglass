//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"
#include <memory>

namespace morphglass {
class NowPlayingView;
}

// A locked phone with a song, a podcast or a radio station.
std::shared_ptr<morphglass::ViewController> makeNowPlayingDemo();

// The songs, in a tile of a control center.
std::shared_ptr<morphglass::NowPlayingView> makeNowPlayingTileDemo();
