//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "UiUi/Images/Image.h"
#include <functional>
#include <memory>
#include <string>

namespace uiui {
class TabBarController;
class ViewController;

// A page of a TabBarController: its item in the bar, and the controller it opens.
class Tab {
    public:
    using ViewControllerProvider = std::function<std::shared_ptr<ViewController>(Tab &)>;

    // The provider runs once, when the tab is first shown. Identifiers are unique within a controller.
    Tab(std::string title,
        std::shared_ptr<const Image> image,
        std::string identifier,
        ViewControllerProvider provider);

    virtual ~Tab();

    const std::string &identifier() const {
        return identifier_;
    }

    const std::string &title() const {
        return title_;
    }

    void setTitle(std::string title);

    const std::shared_ptr<const Image> &image() const {
        return image_;
    }

    void setImage(std::shared_ptr<const Image> image);

    bool isEnabled() const {
        return enabled_;
    }

    void setEnabled(bool enabled);

    // A hidden tab has no item in the bar.
    bool isHidden() const {
        return hidden_;
    }

    void setHidden(bool hidden);

    // Makes the controller on first use.
    const std::shared_ptr<ViewController> &viewController();

    std::shared_ptr<TabBarController> tabBarController() const {
        return owner_.lock();
    }

    private:
    friend class TabBarController;

    void changed();

    std::string title_;
    std::shared_ptr<const Image> image_;
    std::string identifier_;
    ViewControllerProvider provider_;
    std::shared_ptr<ViewController> viewController_;
    std::weak_ptr<TabBarController> owner_;
    bool enabled_ = true;
    bool hidden_ = false;
};
} // namespace uiui
