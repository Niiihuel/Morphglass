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
#include "Morphglass/Views/Switch/Switch.h"

using namespace morphglass;

std::shared_ptr<ViewController> makeRefreshControlDemo(std::string title) {
    auto control = std::make_shared<RefreshControl>();
    const auto weak = std::weak_ptr(control);
    auto status = std::make_shared<Label>();
    status->setText("Never refreshed");
    control->addAction(
        [status, count = 0](const std::shared_ptr<Control> &sender) mutable {
            const auto control = std::static_pointer_cast<RefreshControl>(sender);
            status->setText("Refreshing…");
            ++count;
            const auto finish = [weak = std::weak_ptr(control), status, count](Timer &) {
                status->setText("Refreshed " + std::to_string(count) + (count == 1 ? " time" : " times"));
                if (const auto control = weak.lock()) {
                    control->endRefreshing();
                }
            };
            if (const auto dispatcher = EventDispatcher::eventDispatcherForView(*control)) {
                dispatcher->addTimer(Timer::create(2, false, finish));
            }
        },
        ControlEvent::ValueChanged
    );
    const auto toggle = [](std::function<void(bool)> change) {
        auto result = std::make_shared<Switch>();
        result->addAction(
            [change = std::move(change)](const std::shared_ptr<Control> &sender) {
                change(std::static_pointer_cast<Switch>(sender)->isOn());
            },
            ControlEvent::ValueChanged
        );
        return result;
    };
    const auto titled = toggle([weak](bool on) {
        if (const auto control = weak.lock()) {
            TextAttributes style;
            style.font = Font::systemFont(12);
            style.foregroundColor = Color::secondaryLabel();
            control->setAttributedTitle(
                on ? std::optional(AttributedString("Pull to refresh", style)) : std::nullopt
            );
        }
    });
    const auto tinted = toggle([weak](bool on) {
        if (const auto control = weak.lock()) {
            control->setTintColor(on ? std::optional(Color::systemBlue()) : std::nullopt);
        }
    });
    std::vector<GallerySection> sections{
        {"Status", {GalleryRow::sample(status, 24)}, "Pull the list down and let go."},
        {"Appearance", {GalleryRow::value("Title", titled), GalleryRow::value("Blue Spinner", tinted)}}
    };
    GallerySection messages{"Messages", {}, {}};
    for (int index = 1; index <= 20; ++index) {
        auto label = std::make_shared<Label>();
        label->setText("Message " + std::to_string(index));
        messages.rows.push_back(GalleryRow::sample(label, 24));
    }
    sections.push_back(std::move(messages));
    auto page = std::make_shared<GalleryListPage>(std::move(title), std::move(sections));
    page->collectionView()->setAlwaysBounceVertical(true);
    page->collectionView()->setRefreshControl(control);
    return page;
}
