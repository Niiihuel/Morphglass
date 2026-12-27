//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/DeviceCard/DeviceCardDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Controllers/DeviceCardController/DeviceCardController.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include <algorithm>

namespace {
using namespace morphglass;

// What is in the page: the devices, side by side.
class Devices final : public View {
    public:
    void install() {
        for (const auto *name : {"AirPods", "Earbuds", "Headphones"}) {
            pictures_.push_back(devicePicture(name));
            addSubview(pictures_.back());
        }
    }

    ~Devices() override {
        if (timer_) {
            timer_->invalidate();
        }
    }

    void present(DeviceCard card) {
        const auto controller = viewControllerForAncestor();
        if (controller && !controller->presentedViewController()) {
            shown_ = DeviceCardController::create(std::move(card));
            controller->present(shown_, true);
        }
    }

    // Asks to connect, takes a moment, and tells the batteries.
    void connectAirPods() {
        DeviceCard card{
            .name = "AirPods",
            .picture = devicePicture("AirPods"),
            .message = "The case is open and near. Connect it to play on it, and to see its batteries here.",
            .actionTitle = "Connect"
        };
        const std::weak_ptr<Devices> weak = std::static_pointer_cast<Devices>(shared_from_this());
        card.action = [weak] {
            if (const auto self = weak.lock()) {
                self->connecting();
            }
        };
        present(std::move(card));
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        return {size.width, 150};
    }

    protected:
    void layoutSubviews() override {
        const auto size = bounds().size;
        const double pitch = size.width / static_cast<double>(pictures_.size());
        for (size_t index = 0; index < pictures_.size(); ++index) {
            const auto natural = pictures_[index]->sizeThatFits(size);
            const double scale = std::min((pitch - 24) / natural.width, (size.height - 36) / natural.height);
            const double width = natural.width * scale;
            const double height = natural.height * scale;
            pictures_[index]->setFrame(
                {pitch * (static_cast<double>(index) + 0.5) - width / 2,
                 (size.height - height) / 2,
                 width,
                 height}
            );
        }
    }

    private:
    void connecting() {
        auto card = shown_->card();
        card.actionTitle = "Connecting…";
        card.action = nullptr;
        shown_->setCard(card);
        const auto dispatcher = EventDispatcher::eventDispatcherForView(*this);
        if (!dispatcher) {
            return;
        }
        const std::weak_ptr<DeviceCardController> weak = shown_;
        timer_ = Timer::create(1.2, false, [weak](Timer &) {
            const auto shown = weak.lock();
            if (!shown) {
                return;
            }
            auto card = shown->card();
            card.message.clear();
            card.actionTitle.clear();
            card.parts = {
                {.name = "Left", .batteryLevel = 0.93, .isCharging = true},
                {.name = "Right", .batteryLevel = 0.91, .isCharging = true},
                {.name = "Case", .batteryLevel = 0.58}
            };
            shown->setCard(std::move(card));
        });
        dispatcher->addTimer(timer_);
    }

    std::vector<std::shared_ptr<View>> pictures_;
    std::shared_ptr<DeviceCardController> shown_;
    std::shared_ptr<Timer> timer_;
};
} // namespace

std::shared_ptr<View> devicePicture(const std::string &name) {
    const auto bundle = galleryResourceBundle();
    return std::make_shared<ImageView>(bundle ? Image::named("Devices/" + name, *bundle) : nullptr);
}

std::vector<GallerySection> deviceCardDemoSections() {
    const auto devices = std::make_shared<Devices>();
    devices->install();
    const auto row = [weak = std::weak_ptr(devices)](std::string title, auto action) {
        return GalleryRow::action(std::move(title), [weak, action] {
            if (const auto self = weak.lock()) {
                action(*self);
            }
        });
    };
    return {
        {"Nearby", {GalleryRow::card(devices, 150)}, ""},
        {"Open Its Case",
         {row("AirPods", [](Devices &self) { self.connectAirPods(); }),
          row("Earbuds",
              [](Devices &self) {
                  self.present(
                      {.name = "Earbuds",
                       .parts = {
                           {.picture = devicePicture("Earbuds"), .batteryLevel = 1, .isCharging = true},
                           {.picture = devicePicture("Case"), .batteryLevel = 0.64}
                       }}
                  );
              }),
          row("Headphones",
              [](Devices &self) {
                  self.present(
                      {.name = "Studio Headphones",
                       .picture = devicePicture("Headphones"),
                       .parts = {{.batteryLevel = 0.18}}}
                  );
              })},
         "The pictures are the application's: a photograph, a drawing or a view that moves, of any brand."}
    };
}
