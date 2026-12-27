//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/CollectionViewController/CollectionViewController.h"
#include <functional>
#include <map>

// What the gallery opens on: a photograph under glass, and a tile for every component, under the titles of
// the catalog's sections.
class GalleryOverviewController final : public morphglass::CollectionViewController {
    public:
    explicit GalleryOverviewController(std::function<void(size_t component)> selected);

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

    private:
    class Cell;
    class Header;
    class Hero;

    std::function<void(size_t)> selected_;
    // Kept, so that scrolling does not make them again.
    std::map<size_t, std::shared_ptr<morphglass::View>> tiles_;
    morphglass::CollectionView::CellRegistration<Cell, size_t> cells_;
    morphglass::CollectionView::SupplementaryRegistration<Header> headers_;
    morphglass::CollectionView::SupplementaryRegistration<Hero> heroes_;
};
