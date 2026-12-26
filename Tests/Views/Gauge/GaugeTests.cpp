//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Views/Gauge/Gauge.h"

int main() {
    using namespace morphglass;
    using namespace morphglass::testing;
    ComponentScene f;
    auto gauge = std::make_shared<Gauge>();
    gauge->setRange(10, 50);
    require(gauge->value() == 10, "The value stays within a new range");
    gauge->setValue(80);
    require(gauge->value() == 50, "The value stops at the range's end");
    for (const auto &range : {std::pair{1.0, 1.0}, std::pair{2.0, 1.0}}) {
        bool refused = false;
        try {
            gauge->setRange(range.first, range.second);
        } catch (const std::invalid_argument &) {
            refused = true;
        }
        require(refused && gauge->maximumValue() == 50, "An empty range is refused");
    }
    const double bare = gauge->sizeThatFits({300, 0}).height;
    gauge->setTitle("Speed");
    gauge->setCurrentValueText("50");
    require(gauge->sizeThatFits({300, 0}).height > bare + 30, "The bar makes room for its texts");
    require(gauge->sizeThatFits({300, 0}).width == 300, "A bar takes the width it is given");
    gauge->setGaugeStyle(GaugeStyle::AccessoryCircular);
    const auto ring = gauge->sizeThatFits({300, 0});
    require(ring.width == ring.height, "A ring has a size of its own");
    f.root->view()->addSubview(gauge);
    for (const auto style :
         {GaugeStyle::LinearCapacity,
          GaugeStyle::AccessoryLinear,
          GaugeStyle::AccessoryLinearCapacity,
          GaugeStyle::AccessoryCircular,
          GaugeStyle::AccessoryCircularCapacity}) {
        gauge->setGaugeStyle(style);
        // Down to nothing, and to the ends, where a marker has a bar at one side only.
        for (const auto &frame : {lightmorph::Rect{20, 100, 300, 80}, lightmorph::Rect{20, 100, 0, 0}}) {
            gauge->setFrame(frame);
            for (const double value : {10.0, 30.0, 50.0}) {
                gauge->setValue(value, true);
                f.advance(0.2);
            }
        }
        f.advance(1.5);
        require(!f.scene->hasPendingUpdates(), "The gauge rests once it arrives");
    }
}
