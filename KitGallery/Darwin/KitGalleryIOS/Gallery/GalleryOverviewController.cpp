//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryOverviewController.h"
#include "KitGallery/Darwin/KitGallery/Gallery/GalleryScene.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Tile/GalleryTile.h"
#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryListViewController.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/CollectionViewCompositionalLayout/CollectionViewCompositionalLayout.h"
#include "Morphglass/Views/GradientView/GradientView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Morphglass/Views/Toolbar/Toolbar.h"
#include <algorithm>
#include <array>
#include <cmath>

using namespace morphglass;

namespace {
constexpr double spacing = 16;
constexpr double titleSpacing = 8;
constexpr auto heroKind = "hero";

double marginFor(double width) {
    return width < 500 ? 16 : 24;
}

std::shared_ptr<CollectionViewLayout> makeLayout() {
    auto layout = std::make_shared<CollectionViewCompositionalLayout>(
        [](size_t, const CollectionLayoutEnvironment &environment) {
            using Dimension = CollectionLayoutDimension;
            const double available = environment.container.effectiveContentSize().width;
            const double margin = marginFor(available);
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
    using Dimension = CollectionLayoutDimension;
    CollectionViewCompositionalLayoutConfiguration configuration;
    configuration.boundarySupplementaryItems = {CollectionLayoutBoundarySupplementaryItem::make(
        {Dimension::fractionalWidth(1), Dimension::estimated(280)}, heroKind, RectAlignment::Top
    )};
    layout->setConfiguration(std::move(configuration));
    return layout;
}
} // namespace

// A photograph, and a control on glass that changes it.
class GalleryOverviewController::Hero final : public CollectionReusableView {
    public:
    void configure() {
        if (picture_) {
            return;
        }
        picture_ = std::make_shared<View>();
        picture_->setCornerConfiguration(CornerConfiguration::corners(CornerRadius::fixed(24)));
        picture_->setClipsToBounds(true);
        addSubview(picture_);
        std::vector<Segment> segments;
        for (size_t index = 0; index < photographs_.size(); ++index) {
            auto &photograph = photographs_[index];
            photograph = makeGalleryPhotograph(index, 0);
            photograph->setAlpha(index == 0 ? 1 : 0);
            picture_->addSubview(photograph);
            segments.push_back({std::string(galleryWallpaperTitle(galleryWallpapers[index]))});
        }
        // Dark enough for white letters over the light photographs.
        shade_ = GradientView::create(
            Gradient::linear(
                {{Color::black().withAlphaComponent(0.5f), 0.4}, {Color::black().withAlphaComponent(0), 1}},
                {0, 0.5},
                {0.8, 0.5}
            )
        );
        picture_->addSubview(shade_);
        const auto label = [this](std::string text, FontTextStyle style, FontWeight weight) {
            auto result = std::make_shared<Label>();
            result->setAdjustsFontForContentSizeCategory(true);
            result->setFont(Font::preferredFont(style).withWeight(weight));
            result->setTextColor(Color::white());
            result->setNumberOfLines(0);
            result->setText(std::move(text));
            picture_->addSubview(result);
            return result;
        };
        title_ = label(
            std::to_string(galleryComponentCount()) + " components",
            FontTextStyle::LargeTitle,
            FontWeight::Bold
        );
        caption_ = label("Every tile is the component itself.", FontTextStyle::Body, FontWeight::Medium);

        control_ = std::make_shared<SegmentedControl>();
        control_->setSegments(std::move(segments));
        control_->setSelectedSegmentIndex(0);
        control_->addAction(
            [weak = std::weak_ptr(std::static_pointer_cast<Hero>(shared_from_this()))](const auto &) {
                if (const auto hero = weak.lock()) {
                    hero->showSelection();
                }
            },
            ControlEvent::ValueChanged
        );
        auto item = std::make_shared<BarButtonItem>();
        item->setCustomView(control_);
        bar_ = std::make_shared<Toolbar>();
        bar_->setItems({BarButtonItem::flexibleSpace(), item, BarButtonItem::flexibleSpace()});
        picture_->addSubview(bar_);
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        return {size.width, std::clamp(std::round(size.width * 0.28), 220.0, 340.0) + gap};
    }

    protected:
    void layoutSubviews() override {
        CollectionReusableView::layoutSubviews();
        if (!picture_) {
            return;
        }
        const auto safe = safeAreaInsets();
        const double margin = marginFor(bounds().size.width - safe.left - safe.right);
        // Beside a sidebar the photograph goes on under its glass.
        const double left = safe.left > 0 ? -margin : margin;
        // A television shows nothing at its edges.
        const bool isTelevision = traitCollection().userInterfaceIdiom == UserInterfaceIdiom::TV;
        const double right = isTelevision ? safe.right + margin : safe.right > 0 ? -margin : margin;
        const lightmorph::Size size{bounds().size.width - left - right, bounds().size.height - gap};
        picture_->setFrame({left, 4, size.width, size.height});
        for (const auto &photograph : photographs_) {
            photograph->setFrame({0, 0, size.width, size.height});
        }
        shade_->setFrame({0, 0, size.width, size.height});
        const double x = safe.left > 0 ? safe.left + margin + inset : inset;
        const double width = bounds().size.width - safe.left - safe.right - 2 * (margin + inset);
        const double titleHeight = title_->sizeThatFits({width, size.height}).height;
        title_->setFrame({x, inset, width, titleHeight});
        caption_->setFrame(
            {x, inset + titleHeight + 4, width, caption_->sizeThatFits({width, size.height}).height}
        );
        bar_->setFrame({0, size.height - 44 - 20, size.width, 44});
    }

    private:
    static constexpr double inset = 24;
    static constexpr double gap = 28;

    void showSelection() {
        const auto selection = control_->selectedSegmentIndex();
        View::animateSpring(0.6, 0, 0, 0, {}, [&] {
            for (size_t index = 0; index < photographs_.size(); ++index) {
                photographs_[index]->setAlpha(index == selection ? 1 : 0);
            }
        });
    }

    std::shared_ptr<View> picture_;
    std::array<std::shared_ptr<GalleryWallpaperView>, 4> photographs_;
    std::shared_ptr<GradientView> shade_;
    std::shared_ptr<Label> title_;
    std::shared_ptr<Label> caption_;
    std::shared_ptr<SegmentedControl> control_;
    std::shared_ptr<Toolbar> bar_;
};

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
      ),
      heroes_(heroKind, [](Hero &hero, const std::string &, const IndexPath &) { hero.configure(); }) {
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
    CollectionView &collectionView, const std::string &kind, const IndexPath &indexPath
) {
    if (kind == heroKind) {
        return collectionView.dequeueConfiguredReusableSupplementary(heroes_, indexPath);
    }
    return collectionView.dequeueConfiguredReusableSupplementary(headers_, indexPath);
}

void GalleryOverviewController::didSelectItemAtIndexPath(
    CollectionView &collectionView, const IndexPath &indexPath
) {
    collectionView.deselectItemAtIndexPath(indexPath, false);
    selected_(galleryCatalogSections().at(indexPath.section).components.at(indexPath.item));
}
