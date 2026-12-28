//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/CollectionViewController/CollectionViewController.h"
#include "Morphglass/Views/CollectionViewListCell/CollectionViewListCell.h"
#include <functional>
#include <optional>
#include <string>
#include <vector>

// One row of a gallery list page.
struct GalleryRow {
    enum class Style {
        // A title with a control, such as a switch, at the trailing edge.
        Value,
        // A view across the row between the cell's layout margins.
        Sample,
        // A full-bleed view filling the cell's bounds, clipped by the inset-grouped platter.
        Card,
        // A title that runs an action when the row is selected.
        Action
    };

    static GalleryRow value(std::string text, std::shared_ptr<morphglass::View> control);

    // The sample is as tall as its sizeThatFits for the row's width, unless a height is given.
    static GalleryRow
    sample(std::shared_ptr<morphglass::View> view, std::optional<double> height = std::nullopt);

    static GalleryRow card(std::shared_ptr<morphglass::View> view, double height);

    static GalleryRow action(std::string text, std::function<void()> handler);

    // One whose handler has the row, for what comes out of it.
    static GalleryRow
    source(std::string text, std::function<void(const std::shared_ptr<morphglass::View> &)> handler);

    Style style = Style::Sample;
    std::string text;
    std::shared_ptr<morphglass::View> view;
    std::optional<double> height;
    std::function<void(const std::shared_ptr<morphglass::View> &)> handler;
};

struct GallerySection {
    std::string header;
    std::vector<GalleryRow> rows;
    std::string footer;
};

// A component page laid out as an inset grouped settings-style list:
// each section names a variant and its rows hold the components themselves.
class GalleryListPage final : public morphglass::CollectionViewController {
    public:
    GalleryListPage(std::string title, std::vector<GallerySection> sections);

    const std::vector<GallerySection> &sections() const {
        return sections_;
    }

    void viewDidLoad() override;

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

    bool shouldHighlightItemAtIndexPath(
        morphglass::CollectionView &collectionView, const morphglass::IndexPath &indexPath
    ) override;

    void didSelectItemAtIndexPath(
        morphglass::CollectionView &collectionView, const morphglass::IndexPath &indexPath
    ) override;

    private:
    const GalleryRow &row(const morphglass::IndexPath &indexPath) const;

    std::vector<GallerySection> sections_;
    morphglass::CollectionView::CellRegistration<morphglass::CollectionViewListCell, const GalleryRow *>
        cells_;
    morphglass::CollectionView::SupplementaryRegistration<morphglass::CollectionViewListCell> headers_;
    morphglass::CollectionView::SupplementaryRegistration<morphglass::CollectionViewListCell> footers_;
};
