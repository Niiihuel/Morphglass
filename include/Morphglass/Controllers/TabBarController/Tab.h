//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include "Morphglass/Text/Localization/Localization.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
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

    // Shown on the tab's item, as a red disc if it is empty. No value hides it.
    const std::optional<std::string> &badgeValue() const {
        return badgeValue_;
    }

    void setBadgeValue(std::optional<std::string> value);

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

    protected:
    void changed();

    private:
    friend class TabBarController;

    std::string title_;
    std::shared_ptr<const Image> image_;
    std::optional<std::string> badgeValue_;
    std::string identifier_;
    ViewControllerProvider provider_;
    std::shared_ptr<ViewController> viewController_;
    std::weak_ptr<TabBarController> owner_;
    bool enabled_ = true;
    bool hidden_ = false;
};

// Several tabs under a title. The sidebar lists them, and the bar shows them as one tab that opens the one of
// them that was selected last.
class TabGroup : public Tab {
    public:
    // Throws std::invalid_argument without children.
    TabGroup(
        std::string title,
        std::shared_ptr<const Image> image,
        std::string identifier,
        std::vector<std::shared_ptr<Tab>> children
    );

    const std::vector<std::shared_ptr<Tab>> &children() const {
        return children_;
    }

    // The first one that is enabled and visible until another is chosen. Null without any.
    std::shared_ptr<Tab> selectedChild() const;

    private:
    friend class TabBarController;

    std::vector<std::shared_ptr<Tab>> children_;
    std::weak_ptr<Tab> selectedChild_;
};

// The tab of an app's search. It is the last one of the bar at the bottom, and keeps a circle of its own at
// the trailing edge while a scroll minimizes the others.
class SearchTab : public Tab {
    public:
    explicit SearchTab(
        ViewControllerProvider provider,
        std::string title = Localization::text("Search"),
        std::shared_ptr<const Image> image = nullptr,
        std::string identifier = "search"
    );

    // Whether selecting the tab starts to edit the search of its controller's navigation item, which then
    // takes the place of the bar. Such a tab has its own circle beside the others.
    bool automaticallyActivatesSearch() const {
        return automaticallyActivatesSearch_;
    }

    void setAutomaticallyActivatesSearch(bool activates);

    private:
    bool automaticallyActivatesSearch_ = false;
};
} // namespace morphglass
