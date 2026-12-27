//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Media/MediaPlayer/MediaPlayer.h"
#include <functional>
#include <memory>

// A player with every control, over a show of the gallery's photographs.
std::shared_ptr<morphglass::ViewController> makePlayerDemo();

// Shows what this makes instead, on a platform that plays videos.
void setPlayerDemoMedia(std::function<std::shared_ptr<morphglass::MediaPlayer>()> make);
