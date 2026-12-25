//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "UiUi/Controllers/TabBarController/Tab.h"
#include "UiUi/Controllers/ViewController.h"
#include "UiUi/Views/TabBar/TabBar.h"

namespace uiui {
class TabBarController;
class VisualEffectView;

class TabBarControllerDelegate {
    public:
    virtual ~TabBarControllerDelegate() = default;

    // Asked when the person taps a tab, the selected one included.
    virtual bool shouldSelectTab(TabBarController &controller, const std::shared_ptr<Tab> &tab) {
        return true;
    }

    virtual void didSelectTab(
        TabBarController &controller, const std::shared_ptr<Tab> &tab, const std::shared_ptr<Tab> &previous
    ) {}
};

// A view in a glass capsule above the tab bar, such as a player's controls. The view fills the capsule.
class TabAccessory {
    public:
    explicit TabAccessory(std::shared_ptr<View> contentView) : contentView_(std::move(contentView)) {}

    const std::shared_ptr<View> &contentView() const {
        return contentView_;
    }

    private:
    std::shared_ptr<View> contentView_;
};

// Shows one of several pages, with a floating tab bar to choose it.
// UITabBarController's sidebar, its bar at the top of an iPad and its More page are not modeled.
class TabBarController : public ViewController, public TabBarDelegate {
    public:
    explicit TabBarController(std::vector<std::shared_ptr<Tab>> tabs = {});

    ~TabBarController() override;

    // The selected tab stays selected if it is still among them; otherwise the first one is.
    void setTabs(std::vector<std::shared_ptr<Tab>> tabs);

    const std::vector<std::shared_ptr<Tab>> &tabs() const {
        return tabs_;
    }

    std::shared_ptr<Tab> tab(std::string_view identifier) const;

    // Null only without a tab that is enabled and visible.
    const std::shared_ptr<Tab> &selectedTab() const {
        return selected_;
    }

    // Does not ask or tell the delegate.
    void setSelectedTab(const std::shared_ptr<Tab> &tab);

    std::shared_ptr<ViewController> selectedViewController() const;

    // Loads the controller's view. Its items and selection belong to the controller.
    std::shared_ptr<TabBar> tabBar();

    bool isTabBarHidden() const {
        return barHidden_;
    }

    void setTabBarHidden(bool hidden, bool animated = false);

    const std::shared_ptr<TabAccessory> &bottomAccessory() const {
        return accessory_;
    }

    void setBottomAccessory(std::shared_ptr<TabAccessory> accessory, bool animated = false);

    void setDelegate(const std::shared_ptr<TabBarControllerDelegate> &delegate) {
        delegate_ = delegate;
    }

    std::shared_ptr<TabBarControllerDelegate> delegate() const {
        return delegate_.lock();
    }

    // MARK: TabBarDelegate

    bool shouldSelectItem(TabBar &bar, size_t index) override;

    void didSelectItem(TabBar &bar, size_t index) override;

    protected:
    void loadView() override;

    void viewDidLoad() override;

    void viewWillLayoutSubviews() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    std::vector<std::shared_ptr<ViewController>> childrenForAppearanceForwarding() const override;

    private:
    friend class Tab;

    // The tabs with an item, in the bar's order.
    std::vector<std::shared_ptr<Tab>> visibleTabs() const;

    void tabsChanged();

    void updateItems();

    void select(const std::shared_ptr<Tab> &tab);

    // Returns the selected page to its start: a navigation controller's first page, or else the top of its
    // scroll view.
    void returnToStart();

    // Places the bar and the accessory, and insets the page above them.
    void layoutBars();

    void animateBars(const std::function<void()> &changes, Completion completion = {});

    std::vector<std::shared_ptr<Tab>> tabs_;
    std::shared_ptr<Tab> selected_;
    // The controller on screen, which belongs to `selected_` once the view is loaded.
    std::shared_ptr<ViewController> shown_;
    std::shared_ptr<View> pageView_;
    std::shared_ptr<TabBar> bar_;
    std::shared_ptr<TabAccessory> accessory_;
    std::shared_ptr<VisualEffectView> accessoryView_;
    std::weak_ptr<TabBarControllerDelegate> delegate_;
    bool barHidden_ = false;
};
} // namespace uiui
