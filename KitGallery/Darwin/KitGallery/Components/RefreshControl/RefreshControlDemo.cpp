//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/RefreshControl/RefreshControlDemo.h"
#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryListPage.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/RefreshControl/RefreshControl.h"

using namespace morphglass;

std::shared_ptr<ViewController> makeRefreshControlDemo(std::string title) {
    auto control = std::make_shared<RefreshControl>();
    control->addAction(
        [](const std::shared_ptr<Control> &sender) {
            const auto finish =
                [weak = std::weak_ptr(std::static_pointer_cast<RefreshControl>(sender))](Timer &) {
                    if (const auto control = weak.lock()) {
                        control->endRefreshing();
                    }
                };
            if (const auto dispatcher = EventDispatcher::eventDispatcherForView(*sender)) {
                dispatcher->addTimer(Timer::create(2, false, finish));
            }
        },
        ControlEvent::ValueChanged
    );
    GallerySection messages{"Pull to refresh", {}};
    for (int index = 1; index <= 20; ++index) {
        auto label = std::make_shared<Label>();
        label->setText("Message " + std::to_string(index));
        messages.rows.push_back(GalleryRow::sample(label, 24));
    }
    auto page = std::make_shared<GalleryListPage>(std::move(title), std::vector{std::move(messages)});
    page->collectionView()->setAlwaysBounceVertical(true);
    page->collectionView()->setRefreshControl(control);
    return page;
}
