//
//  Created by ktiays on 2026/9/23.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include <optional>

namespace morphglass {
class NavigationBar;
class SearchController;
enum class BackButtonDisplayMode { Default, Generic, Minimal };

// Controls whether an item displays a large title when its navigation bar prefers large titles.
// Automatic inherits the mode from the item below it. Inline draws the root
// item's title (or that of an item hiding its back button) in the bar's row in the large title style,
// without the large title below the row, unless the item has a title view; any other item takes it as
// Always. In a navigation controller the row shows the plain title once the content has scrolled 4 points
// past its edge.
enum class LargeTitleDisplayMode { Automatic, Always, Never, Inline };

// Where a navigation controller shows an item's search: Stacked is below the title, Integrated is with the
// bar's or the toolbar's items, which on a phone is a glass field of its own at the bottom. Automatic is
// Integrated on a phone. IntegratedButton is as Integrated, but until it is active it is a button, also where
// a field has room.
//
// On a phone the button is at the bottom of the screen, where it opens into the field over the keyboard, or
// the last one of the bar when there is a toolbar or a tab bar there, where the field takes the bar's place.
enum class SearchBarPlacement { Automatic, Integrated, IntegratedButton, Stacked };

class BarButtonItemGroup;

class NavigationItem {
    public:
    explicit NavigationItem(std::string title = {});

    const std::string &title() const {
        return title_;
    }

    void setTitle(std::string title);

    const std::string &subtitle() const {
        return subtitle_;
    }

    void setSubtitle(std::string subtitle);

    LargeTitleDisplayMode largeTitleDisplayMode() const {
        return largeTitleDisplayMode_;
    }

    void setLargeTitleDisplayMode(LargeTitleDisplayMode mode);

    std::shared_ptr<View> titleView() const {
        return titleView_;
    }

    void setTitleView(std::shared_ptr<View> view);

    const std::optional<std::string> &backButtonTitle() const {
        return backButtonTitle_;
    }

    void setBackButtonTitle(std::optional<std::string> title);

    BackButtonDisplayMode backButtonDisplayMode() const {
        return backButtonDisplayMode_;
    }

    void setBackButtonDisplayMode(BackButtonDisplayMode mode);

    std::shared_ptr<BarButtonItem> backBarButtonItem() const {
        return backBarButtonItem_;
    }

    void setBackBarButtonItem(std::shared_ptr<BarButtonItem> item);

    bool hidesBackButton() const {
        return hidesBackButton_;
    }

    void setHidesBackButton(bool hidden);

    bool leftItemsSupplementBackButton() const {
        return leftItemsSupplementBackButton_;
    }

    void setLeftItemsSupplementBackButton(bool supplement);

    const std::vector<std::shared_ptr<BarButtonItem>> &leftBarButtonItems() const {
        return leftItems_;
    }

    // An equal array changes nothing; otherwise the bar showing the item as its top item updates its
    // content, animated through the same glass resolver as a navigation transition when `animated` is
    // true.
    void setLeftBarButtonItems(std::vector<std::shared_ptr<BarButtonItem>> items, bool animated = false);

    const std::vector<std::shared_ptr<BarButtonItem>> &rightBarButtonItems() const {
        return rightItems_;
    }

    void setRightBarButtonItems(std::vector<std::shared_ptr<BarButtonItem>> items, bool animated = false);

    // Both in reading order. They replace the bar button items of their side, which list them from the edge.
    void setLeadingItemGroups(std::vector<std::shared_ptr<BarButtonItemGroup>> groups, bool animated = false);

    void
    setTrailingItemGroups(std::vector<std::shared_ptr<BarButtonItemGroup>> groups, bool animated = false);

    // Empty if the items of the side were set by themselves.
    const std::vector<std::shared_ptr<BarButtonItemGroup>> &leadingItemGroups() const {
        return leadingGroups_;
    }

    const std::vector<std::shared_ptr<BarButtonItemGroup>> &trailingItemGroups() const {
        return trailingGroups_;
    }

    void setLeftBarButtonItem(std::shared_ptr<BarButtonItem> item);

    void setRightBarButtonItem(std::shared_ptr<BarButtonItem> item);

    // The navigation controller shows its search bar where preferredSearchBarPlacement says.
    const std::shared_ptr<SearchController> &searchController() const {
        return searchController_;
    }

    void setSearchController(std::shared_ptr<SearchController> searchController);

    SearchBarPlacement preferredSearchBarPlacement() const {
        return searchBarPlacement_;
    }

    void setPreferredSearchBarPlacement(SearchBarPlacement placement);

    // Whether an integrated search of a phone may be at the bottom, where the toolbar is. Otherwise it is in
    // the bar, as a button unless the phone is on its side.
    bool searchBarPlacementAllowsToolbarIntegration() const {
        return allowsToolbarSearch_;
    }

    void setSearchBarPlacementAllowsToolbarIntegration(bool allows);

    // A search bar below the title gives its room to the content that scrolls away from its top, and takes it
    // back there. Otherwise it stays.
    bool hidesSearchBarWhenScrolling() const {
        return hidesSearchBarWhenScrolling_;
    }

    void setHidesSearchBarWhenScrolling(bool hides);

    std::string resolvedBackButtonTitle() const;

    // Row title for this item in the back button's history menu (excluding generic titles): uses the
    // back bar button item's title, else the back button title, else the item's title; the display
    // mode does not apply.
    std::string backMenuTitle() const;

    private:
    friend class NavigationBar;
    friend class NavigationBarContentView;
    friend class NavigationController;
    friend class TabBarController;
    void observe(const std::shared_ptr<View> &view);

    void invalidate();

    void observeButtons();

    // How far the item's content has scrolled off the scroll edge, 0 at the edge and 1 four points past
    // it, as the navigation controller reports it. Zero until reported.
    double manualScrollEdgeAppearanceProgress() const {
        return manualScrollEdgeAppearanceProgress_;
    }

    // Clamps to [0, 1] and returns whether the value changed; the navigation controller notifies the
    // bar when it changes.
    bool setManualScrollEdgeAppearanceProgress(double progress);

    std::string title_;
    std::string subtitle_;
    std::shared_ptr<View> titleView_;
    std::optional<std::string> backButtonTitle_;
    std::shared_ptr<BarButtonItem> backBarButtonItem_;
    std::vector<std::shared_ptr<BarButtonItem>> leftItems_;
    std::vector<std::shared_ptr<BarButtonItemGroup>> leadingGroups_;
    std::vector<std::shared_ptr<BarButtonItemGroup>> trailingGroups_;
    std::vector<std::shared_ptr<BarButtonItem>> rightItems_;
    std::vector<std::weak_ptr<View>> observers_;
    BackButtonDisplayMode backButtonDisplayMode_ = BackButtonDisplayMode::Default;
    bool hidesBackButton_ = false;
    LargeTitleDisplayMode largeTitleDisplayMode_ = LargeTitleDisplayMode::Automatic;
    bool leftItemsSupplementBackButton_ = false;
    std::shared_ptr<SearchController> searchController_;
    SearchBarPlacement searchBarPlacement_ = SearchBarPlacement::Automatic;
    bool allowsToolbarSearch_ = true;
    bool hidesSearchBarWhenScrolling_ = true;
    double manualScrollEdgeAppearanceProgress_ = 0;
};
} // namespace morphglass
