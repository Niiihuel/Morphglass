//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/LiquidLens/LiquidLensDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/TabBar/TabBarDemo.h"
#include "Morphglass/Views/Switch/Switch.h"

std::shared_ptr<morphglass::View> makeLiquidLensDemo() {
    auto scene = TabBarDemoScene::create();
    for (int i = 0; i < 4; ++i) {
        auto control = std::make_shared<morphglass::Switch>();
        control->setFrame({140.0 + i * 95, 220, 63, 28});
        control->setOn(i % 2 != 0);
        control->setEnabled(i < 2);
        scene->addSubview(control);
    }
    return scene;
}
