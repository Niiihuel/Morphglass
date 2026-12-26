//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Controllers/SearchController/SearchController.h"
#include "Morphglass/Controllers/SplitViewController/SplitViewController.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/OutlineView/OutlineView.h"
#include <optional>
#include <string_view>
#include <vector>

struct GalleryCatalogSection {
    std::string_view title;
    std::string_view symbol;
    std::vector<size_t> components;
};

const std::vector<GalleryCatalogSection> &galleryCatalogSections();

// The component catalog, with its sections folded under the overview, and a search. Selecting a row shows
// the component's page in the secondary column or pushed on the stack.
class GalleryListViewController final : public morphglass::ViewController,
                                        public morphglass::SearchResultsUpdating {
    public:
    GalleryListViewController();

    // Marks the row of the component on show, or the overview's.
    void setActiveComponent(std::optional<size_t> component);

    void showComponent(size_t component, bool animated);

    void showOverview();

    // Kept, to return to where it was scrolled.
    const std::shared_ptr<morphglass::ViewController> &overview();

    void updateSearchResults(morphglass::SearchController &search) override;

    bool showsOptionsMenu() const {
        return showsOptionsMenu_;
    }

    void setShowsOptionsMenu(bool shows);

    bool autoHidesHomeIndicator() const {
        return *autoHidesHomeIndicator_;
    }

    void setAutoHidesHomeIndicator(bool autoHides);

    bool prefersHomeIndicatorAutoHidden() const override;

    std::shared_ptr<const bool> autoHidesHomeIndicatorState() const {
        return autoHidesHomeIndicator_;
    }

    protected:
    void loadView() override;

    void viewDidLoad() override;

    void viewWillAppear(bool animated) override;

    void traitCollectionDidChange(const morphglass::TraitCollection &previous) override;

    private:
    bool isSidebar() const;

    void showRows();

    void showSelection();

    std::optional<size_t> componentAt(const morphglass::OutlineView::Path &path) const;

    void configureOptionsBarButtonItem();

    std::shared_ptr<morphglass::Menu> makeOptionsMenu();

    std::shared_ptr<morphglass::OutlineView> outline_;
    std::shared_ptr<morphglass::ViewController> overview_;
    std::string query_;
    std::vector<size_t> found_;
    std::optional<size_t> activeComponent_;
    std::shared_ptr<bool> autoHidesHomeIndicator_ = std::make_shared<bool>(false);
    std::shared_ptr<morphglass::BarButtonItem> optionsItem_;
    bool showsOptionsMenu_ = false;
};

// The compact-layout gallery: a navigation stack rooted at the component list, optionally showing one
// component's page on top of it. The compact scenes the performance scripts replay.
std::shared_ptr<morphglass::NavigationController>
makeGalleryNavigationController(std::optional<size_t> initialComponent = std::nullopt);

// The split-view gallery: a split view with the component list in its sidebar and
// `initialComponent`, or the overview, beside it. Horizontally compact, it collapses to the list's navigation
// stack, with the same on top of the list.
std::shared_ptr<morphglass::SplitViewController>
makeGallerySplitViewController(std::optional<size_t> initialComponent = std::nullopt);
