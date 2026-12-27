//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
namespace detail::deviceCard {
class CardView;
class TransitioningDelegate;
} // namespace detail::deviceCard

// What has a battery of its own in a device: the earbuds, their case, or all of it.
struct DevicePart {
    // An ImageView with any picture, or a view that moves. It is made to fit by its sizeThatFits, and margins
    // in the picture make it smaller than the others.
    std::shared_ptr<View> picture;
    // Beneath the level. Without one there is nothing.
    std::string name;
    // 0 to 1.
    std::optional<double> batteryLevel;
    bool isCharging = false;
};

// Everything in the card. What is empty takes no room.
struct DeviceCard {
    std::string name;
    // All of the device, above its parts, whose own pictures do not show then.
    std::shared_ptr<View> picture;
    std::vector<DevicePart> parts;
    // In small letters above the button.
    std::string message;
    // The button is dim without an action.
    std::string actionTitle;
    std::function<void()> action;
};

// The card that comes up when a device is near, as iOS does with AirPods: its picture, and a button to
// connect it or the levels of its batteries. Present it like any controller. A drag down, a tap outside and
// its button close it.
class DeviceCardController final : public ViewController {
    public:
    static std::shared_ptr<DeviceCardController> create(DeviceCard card);

    ~DeviceCardController() override;

    const DeviceCard &card() const {
        return card_;
    }

    // While it is presented what changes fades, what stays moves to its place, and the card grows or shrinks:
    // from "Connect" to the batteries, for example. A picture that is the same view stays.
    void setCard(DeviceCard card);

    protected:
    void loadView() override;

    private:
    explicit DeviceCardController(DeviceCard card);

    DeviceCard card_;
    std::shared_ptr<detail::deviceCard::CardView> cardView_;
    std::shared_ptr<detail::deviceCard::TransitioningDelegate> transitioningDelegate_;
};
} // namespace morphglass
