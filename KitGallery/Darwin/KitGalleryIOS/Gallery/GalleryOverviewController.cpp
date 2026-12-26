//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryOverviewController.h"
#include "KitGallery/Darwin/KitGallery/Gallery/GalleryScene.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Tile/GalleryTile.h"
#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryListViewController.h"
#include "Morphglass/Views/CollectionViewCompositionalLayout/CollectionViewCompositionalLayout.h"
#include "Morphglass/Views/Label/Label.h"
#include <cmath>

using namespace morphglass;

namespace {
constexpr double spacing = 16;
constexpr double titleSpacing = 8;

std::shared_ptr<CollectionViewLayout> makeLayout() {
    return std::make_shared<CollectionViewCompositionalLayout>(
        [](size_t, const CollectionLayoutEnvironment &environment) {
            using Dimension = CollectionLayoutDimension;
            const double available = environment.container.effectiveContentSize().width;
            const double margin = available < 500 ? 16 : 24;
            const double width = available - 2 * margin;
            const int columns = width < 520 ? 2 : width < 860 ? 3 : width < 1240 ? 4 : 5;
            const double tile = std::floor((width - spacing * (columns - 1)) / columns);
            // With room for the letters of a font taller than the system's.
            const double title =
                1.3 *
                Font::preferredFont(FontTextStyle::Subheadline, environment.traitCollection).lineHeight();
            const auto height =
                Dimension::absolute(std::floor(tile * 9 / 16) + titleSpacing + std::ceil(title));
            auto group = CollectionLayoutGroup::horizontal(
                {Dimension::fractionalWidth(1), height},
                {CollectionLayoutItem::make({Dimension::absolute(tile), Dimension::fractionalHeight(1)})}
            );
            group->setInterItemSpacing(CollectionLayoutSpacing::fixed(spacing));
            auto section = CollectionLayoutSection::make(group);
            section->setInterGroupSpacing(spacing);
            section->setContentInsets({12, margin, 36, margin});
            section->setBoundarySupplementaryItems({CollectionLayoutBoundarySupplementaryItem::make(
                {Dimension::fractionalWidth(1), Dimension::estimated(28)},
                CollectionElementKindSectionHeader,
                RectAlignment::Top
            )});
            return section;
        }
    );
}
} // namespace

class GalleryOverviewController::Cell final : public CollectionViewCell {
    public:
    void show(const std::shared_ptr<View> &tile, std::string title) {
        if (!title_) {
            title_ = std::make_shared<Label>();
            title_->setAdjustsFontForContentSizeCategory(true);
            title_->setFont(Font::preferredFont(FontTextStyle::Subheadline).withWeight(FontWeight::Semibold));
            contentView()->addSubview(title_);
        }
        title_->setText(std::move(title));
        if (tile_ != tile) {
            // Another cell may show it by now.
            if (tile_ && tile_->superview() == contentView()) {
                tile_->removeFromSuperview();
            }
            tile_ = tile;
            tile_->setCornerConfiguration(CornerConfiguration::corners(CornerRadius::fixed(16)));
            contentView()->addSubview(tile_);
        }
        setNeedsLayout();
    }

    void setHighlighted(bool highlighted) override {
        CollectionViewCell::setHighlighted(highlighted);
        if (tile_) {
            View::animateSpring(0.3, 0, 0, 0, {}, [tile = tile_, highlighted] {
                tile->setAlpha(highlighted ? 0.7 : 1);
            });
        }
    }

    protected:
    void layoutSubviews() override {
        CollectionViewCell::layoutSubviews();
        if (!tile_) {
            return;
        }
        const auto size = contentView()->bounds().size;
        const double height = std::floor(size.width * 9 / 16);
        tile_->setFrame({0, 0, size.width, height});
        title_->setFrame({2, height + titleSpacing, size.width - 4, size.height - height - titleSpacing});
    }

    private:
    std::shared_ptr<View> tile_;
    std::shared_ptr<Label> title_;
};

class GalleryOverviewController::Header final : public CollectionReusableView {
    public:
    void setTitle(std::string title) {
        if (!label_) {
            label_ = std::make_shared<Label>();
            label_->setAdjustsFontForContentSizeCategory(true);
            label_->setFont(Font::preferredFont(FontTextStyle::Title2).withWeight(FontWeight::Bold));
            addSubview(label_);
        }
        label_->setText(std::move(title));
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        return label_ ? lightmorph::Size{size.width, label_->sizeThatFits(size).height} : size;
    }

    protected:
    void layoutSubviews() override {
        CollectionReusableView::layoutSubviews();
        if (label_) {
            label_->setFrame(bounds());
        }
    }

    private:
    std::shared_ptr<Label> label_;
};

GalleryOverviewController::GalleryOverviewController(std::function<void(size_t)> selected)
    : CollectionViewController(makeLayout()), selected_(std::move(selected)),
      cells_([this](Cell &cell, const IndexPath &, const size_t &component) {
          auto &tile = tiles_[component];
          if (!tile) {
              tile = makeGalleryTile(component);
          }
          cell.show(tile, std::string(galleryComponentName(component)));
      }),
      headers_(
          CollectionElementKindSectionHeader,
          [](Header &header, const std::string &, const IndexPath &indexPath) {
              header.setTitle(std::string(galleryCatalogSections().at(indexPath.section).title));
          }
      ) {
    setTitle("Components");
    setInstallsStandardGestureForInteractiveMovement(false);
}

size_t GalleryOverviewController::numberOfSections(CollectionView &) {
    return galleryCatalogSections().size();
}

size_t GalleryOverviewController::numberOfItemsInSection(CollectionView &, size_t section) {
    return galleryCatalogSections().at(section).components.size();
}

std::shared_ptr<CollectionViewCell> GalleryOverviewController::cellForItemAtIndexPath(
    CollectionView &collectionView, const IndexPath &indexPath
) {
    return collectionView.dequeueConfiguredReusableCell(
        cells_, indexPath, galleryCatalogSections().at(indexPath.section).components.at(indexPath.item)
    );
}

std::shared_ptr<CollectionReusableView> GalleryOverviewController::viewForSupplementaryElementOfKind(
    CollectionView &collectionView, const std::string &, const IndexPath &indexPath
) {
    return collectionView.dequeueConfiguredReusableSupplementary(headers_, indexPath);
}

void GalleryOverviewController::didSelectItemAtIndexPath(
    CollectionView &collectionView, const IndexPath &indexPath
) {
    collectionView.deselectItemAtIndexPath(indexPath, false);
    selected_(galleryCatalogSections().at(indexPath.section).components.at(indexPath.item));
}
