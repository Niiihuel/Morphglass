//
//  Created by niihuel on 2026/12/24.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/RoutePickerController/RoutePickerController.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

// One picker of the Route Picker page: the row that presents it, and the picker's song and outputs.
struct RoutePickerDemoSample {
    std::string section;
    std::string name;
    std::string song;
    size_t outputs = 3;
    // Another output joins the list after the picker opens, or leaves it the next time.
    bool changes = false;
};

const std::vector<RoutePickerDemoSample> &routePickerDemoSamples();

std::string_view routePickerDemoArtist();

// The AirPlay symbol, drawn here as the gallery ships no symbol artwork.
std::shared_ptr<const morphglass::Image> routePickerDemoSymbol();

// The sample's picker, which keeps its outputs between presentations. Choosing an output or changing its
// volume reports it to `changed`.
std::shared_ptr<morphglass::RoutePickerController> makeDemoRoutePicker(
    const RoutePickerDemoSample &sample, std::function<void(const morphglass::AudioRoute &)> changed
);

// Presents the sample's picker from `presenter`, centered on `source` when there is one, unless another
// presentation or a transition is in progress there. Returns whether it presented.
bool presentDemoRoutePicker(
    const std::shared_ptr<morphglass::ViewController> &presenter,
    const RoutePickerDemoSample &sample,
    const std::shared_ptr<morphglass::RoutePickerController> &picker,
    const std::shared_ptr<morphglass::View> &source = nullptr
);

// The standalone preview the desktop gallery shows: a button for each sample over a controller that presents
// the pickers, and the last output that changed.
std::shared_ptr<morphglass::View> makeRoutePickerDemo();
