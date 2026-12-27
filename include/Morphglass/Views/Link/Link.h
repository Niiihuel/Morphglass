//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ActivityViewController/ActivityViewController.h"
#include "Morphglass/Views/Button/Button.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace morphglass {
// A plain button that opens an address where the platform opens them, such as the browser.
class Link : public Button {
    public:
    static std::shared_ptr<Link> create(std::string title, std::string destination);

    Link();

    const std::string &destination() const {
        return destination_;
    }

    void setDestination(std::string destination) {
        destination_ = std::move(destination);
    }

    protected:
    AccessibilityTraits accessibilityRole() const override {
        return AccessibilityTraits::Link;
    }

    private:
    std::string destination_;
};

// Opens the help of what is around it: a question mark in a circle.
class HelpLink : public Link {
    public:
    static std::shared_ptr<HelpLink> create(std::string destination);

    // The app shows its help by itself.
    static std::shared_ptr<HelpLink> create(std::function<void()> action);
};

// Offers what can be done with an item. Without a title it says "Share...".
class ShareLink : public Button {
    public:
    static std::shared_ptr<ShareLink> create(SharedItem item, std::string title = {});

    ShareLink();

    const std::vector<SharedItem> &items() const {
        return items_;
    }

    void setItems(std::vector<SharedItem> items) {
        items_ = std::move(items);
    }

    // What the app can do with them, besides what every platform can.
    void setActivities(std::vector<Activity> activities) {
        activities_ = std::move(activities);
    }

    private:
    std::vector<SharedItem> items_;
    std::vector<Activity> activities_;
};
} // namespace morphglass
