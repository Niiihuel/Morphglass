//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/CollectionViewController/CollectionViewController.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Controllers/SplitViewController/SplitViewController.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/CollectionViewListCell/CollectionViewListCell.h"
#include <optional>
#include <string_view>
#include <vector>

struct GalleryCatalogSection {
    std::string_view title;
    std::vector<size_t> components;
};

const std::vector<GalleryCatalogSection> &galleryCatalogSections();

std::string_view galleryComponentSymbolName(size_t component);

size_t galleryComponentAtIndexPath(const morphglass::IndexPath &indexPath);

morphglass::IndexPath galleryIndexPathForComponent(size_t component);

// The component catalog: a sidebar in an expanded split view, or an inset grouped list when
// collapsed. Selecting a row shows the component's page in the secondary column or pushed on the stack.
class GalleryListViewController final : public morphglass::CollectionViewController,
                                        public morphglass::SplitViewController::Delegate {
    public:
    GalleryListViewController();

    size_t numberOfSections(morphglass::CollectionView &collectionView) override;

    size_t numberOfItemsInSection(morphglass::CollectionView &collectionView, size_t section) override;

    std::shared_ptr<morphglass::CollectionViewCell> cellForItemAtIndexPath(
        morphglass::CollectionView &collectionView, const morphglass::IndexPath &indexPath
    ) override;

    std::shared_ptr<morphglass::CollectionReusableView> viewForSupplementaryElementOfKind(
        morphglass::CollectionView &collectionView,
        const std::string &kind,
        const morphglass::IndexPath &indexPath
    ) override;

    void didSelectItemAtIndexPath(
        morphglass::CollectionView &collectionView, const morphglass::IndexPath &indexPath
    ) override;

    void setActiveComponent(size_t component);

    size_t activeComponent() const {
        return activeComponent_;
    }

    bool isSidebarAppearance() const {
        return sidebarAppearance_;
    }

    void showComponent(size_t component, bool animated);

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

    // A collapsing split view shows the list until a component has been chosen.
    morphglass::SplitViewController::Column topColumnForCollapsingToProposedTopColumn(
        morphglass::SplitViewController &split, morphglass::SplitViewController::Column proposed
    ) override;

    protected:
    void viewDidLoad() override;

    void viewWillAppear(bool animated) override;

    void traitCollectionDidChange(const morphglass::TraitCollection &previous) override;

    private:
    bool prefersSidebar() const;

    void applyAppearanceIfNeeded(bool force);

    void configureOptionsBarButtonItem();

    std::shared_ptr<morphglass::Menu> makeOptionsMenu();

    morphglass::CollectionView::CellRegistration<morphglass::CollectionViewListCell, size_t> cells_;
    morphglass::CollectionView::SupplementaryRegistration<morphglass::CollectionViewListCell> headers_;
    std::shared_ptr<bool> autoHidesHomeIndicator_ = std::make_shared<bool>(false);
    std::shared_ptr<morphglass::BarButtonItem> optionsItem_;
    size_t activeComponent_ = 0;
    bool showsOptionsMenu_ = false;
    bool sidebarAppearance_ = false;
    bool showsChosenComponent_ = false;
};

// The compact-layout gallery: a navigation stack rooted at the component list, optionally showing one
// component's page on top of it. The compact scenes the performance scripts replay.
std::shared_ptr<morphglass::NavigationController>
makeGalleryNavigationController(std::optional<size_t> initialComponent = std::nullopt);

// The split-view gallery: a split view with the component list in its sidebar and a component's
// page beside it, `initialComponent` or the first one. Horizontally compact, it collapses to the list's
// navigation stack, showing `initialComponent` on top of the list when one is given.
std::shared_ptr<morphglass::SplitViewController>
makeGallerySplitViewController(std::optional<size_t> initialComponent = std::nullopt);
