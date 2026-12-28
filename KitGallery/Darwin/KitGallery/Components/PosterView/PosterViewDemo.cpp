//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/PosterView/PosterViewDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/PosterView/PosterView.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

using namespace morphglass;

namespace {
// One text over another.
class CardText final : public View {
    public:
    CardText(const char *title, const char *text) : texts_{title, text} {}

    void install() {
        for (size_t index = 0; index < labels_.size(); ++index) {
            labels_[index] = std::make_shared<Label>();
            labels_[index]->setText(texts_[index]);
            labels_[index]->setFont(
                Font::preferredFont(index == 0 ? FontTextStyle::Headline : FontTextStyle::Subheadline)
            );
            labels_[index]->setAdjustsFontForContentSizeCategory(true);
            labels_[index]->setTextColor(index == 0 ? Color::label() : Color::secondaryLabel());
            addSubview(labels_[index]);
        }
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        const double margin = size.height * 0.2;
        double y = margin;
        for (const auto &label : labels_) {
            const double height = label->sizeThatFits({}).height;
            label->setFrame({margin, y, std::max(0.0, size.width - 2 * margin), height});
            y += height;
        }
    }

    private:
    std::array<const char *, 2> texts_;
    std::array<std::shared_ptr<Label>, 2> labels_;
};

struct Shelf {
    std::shared_ptr<Label> title;
    std::shared_ptr<ScrollView> scroll;
    std::vector<std::shared_ptr<View>> items;
    // On a phone and on a television.
    double width;
    double televisionWidth;
    // Without one, as high as each item is.
    std::optional<double> ratio;
};

class ShelvesView final : public ScrollView {
    public:
    void install() {
        setBackgroundColor(Color::systemGroupedBackground());
        setAlwaysBounceVertical(true);
        const auto bundle = galleryResourceBundle();
        const auto picture = [&](const char *name) {
            return bundle ? Image::named(std::string("Wallpapers/") + name, *bundle) : nullptr;
        };
        std::vector<std::shared_ptr<View>> films;
        for (const auto &[image, title, subtitle] :
             {std::tuple{"SeaLight", "Low Tide", "Drama"},
              std::tuple{"DunesLight", "The Long Walk", "Adventure"},
              std::tuple{"SunsetDark", "Last Light", "Romance"},
              std::tuple{"MountainsLight", "Up There", "Documentary"},
              std::tuple{"CoastLight", "The Harbor", "Mystery"},
              std::tuple{"FlowersLight", "In Bloom", "Comedy"},
              std::tuple{"WavesDark", "Undertow", "Thriller"}}) {
            const auto poster = PosterView::create(picture(image), title, subtitle);
            poster->setAspectRatio(9.0 / 16);
            films.push_back(poster);
        }
        add("Up Next", std::move(films), 220, 360);
        std::vector<std::shared_ptr<View>> albums;
        for (const auto &[image, title] :
             {std::tuple{"WavesLight", "Tides"},
              std::tuple{"SkyLight", "Open Air"},
              std::tuple{"DunesDark", "Night Sand"},
              std::tuple{"SunsetLight", "Golden"},
              std::tuple{"SeaDark", "Deep"},
              std::tuple{"FlowersDark", "Garden"},
              std::tuple{"MountainsDark", "Ridge"},
              std::tuple{"CoastDark", "Shore"}}) {
            const auto poster = PosterView::create(picture(image), title);
            poster->setAspectRatio(1);
            albums.push_back(poster);
        }
        add("Albums", std::move(albums), 140, 260);
        std::vector<std::shared_ptr<View>> cards;
        for (const auto &[title, text] :
             {std::tuple{"New Episodes", "Every Thursday"},
              std::tuple{"For the Family", "Films for all ages"},
              std::tuple{"In 4K", "The sharpest picture"},
              std::tuple{"Ending Soon", "Until the end of the month"}}) {
            const auto content = std::make_shared<CardText>(title, text);
            content->install();
            cards.push_back(CardView::create(content));
        }
        add("Collections", std::move(cards), 240, 420, 0.38);
    }

    protected:
    void layoutSubviews() override {
        const auto traits = traitCollection();
        const bool television = traits.userInterfaceIdiom == UserInterfaceIdiom::TV;
        // A column over it, as in a split view.
        const auto safe = safeAreaInsets();
        const double margin = television ? 40 : 20;
        const double spacing = television ? 40 : 14;
        const double width = bounds().size.width;
        const double room = width - safe.left - safe.right;
        double y = television ? 20 : 12;
        for (const auto &shelf : shelves_) {
            const double title = shelf.title->sizeThatFits({}).height;
            shelf.title->setFrame({safe.left + margin, y, std::max(0.0, room - 2 * margin), title});
            y += title + (television ? 24 : 10);
            const double itemWidth = television ? shelf.televisionWidth : shelf.width;
            double x = 0;
            double height = 0;
            for (const auto &item : shelf.items) {
                const double itemHeight =
                    shelf.ratio ? itemWidth * *shelf.ratio : item->sizeThatFits({itemWidth, 0}).height;
                item->setFrame({x, 0, itemWidth, itemHeight});
                x += itemWidth + spacing;
                height = std::max(height, itemHeight);
            }
            shelf.scroll->setContentInset({0, margin, 0, margin});
            shelf.scroll->setContentSize({std::max(0.0, x - spacing), height});
            const bool first = shelf.scroll->bounds().size.width <= 0;
            shelf.scroll->setFrame({0, y, width, height});
            if (first) {
                shelf.scroll->setContentOffset(shelf.scroll->minimumContentOffset(), false);
            }
            y += height + (television ? 60 : 24);
        }
        setContentSize({width, y});
        ScrollView::layoutSubviews();
    }

    private:
    void
    add(const char *title,
        std::vector<std::shared_ptr<View>> items,
        double width,
        double televisionWidth,
        std::optional<double> ratio = std::nullopt) {
        Shelf shelf{
            std::make_shared<Label>(),
            std::make_shared<ScrollView>(),
            std::move(items),
            width,
            televisionWidth,
            ratio
        };
        shelf.title->setText(title);
        shelf.title->setFont(Font::preferredFont(FontTextStyle::Title3));
        shelf.title->setAdjustsFontForContentSizeCategory(true);
        // What comes closer goes past it.
        shelf.scroll->setClipsToBounds(false);
        shelf.scroll->setShowsHorizontalScrollIndicator(false);
        for (const auto &item : shelf.items) {
            shelf.scroll->addSubview(item);
        }
        addSubview(shelf.title);
        addSubview(shelf.scroll);
        shelves_.push_back(std::move(shelf));
    }

    std::vector<Shelf> shelves_;
};

class ShelvesController final : public ViewController {
    protected:
    void loadView() override {
        const auto shelves = std::make_shared<ShelvesView>();
        shelves->install();
        setView(shelves);
    }
};
} // namespace

std::shared_ptr<ViewController> makePosterViewDemo() {
    return std::make_shared<ShelvesController>();
}
