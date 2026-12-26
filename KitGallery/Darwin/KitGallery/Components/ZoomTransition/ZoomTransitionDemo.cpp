//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/ZoomTransition/ZoomTransitionDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include <algorithm>
#include <array>

using namespace morphglass;

namespace {
constexpr double margin = 16;
constexpr double gap = 12;

struct Place {
    const char *name;
    const char *light;
    const char *dark;
    const char *text;
};

constexpr std::array places{
    Place{
        "Waves",
        "Wallpapers/WavesLight",
        "Wallpapers/WavesDark",
        "Water that never holds the same shape twice."
    },
    Place{
        "Coast", "Wallpapers/CoastLight", "Wallpapers/CoastDark", "Where the road ends and the wind starts."
    },
    Place{
        "Sunset", "Wallpapers/SunsetLight", "Wallpapers/SunsetDark", "The last warm minutes of a long day."
    },
    Place{
        "Mountains",
        "Wallpapers/MountainsLight",
        "Wallpapers/MountainsDark",
        "Quiet, and further than they look."
    },
};

class Picture final : public ImageView {
    public:
    explicit Picture(size_t place) : place_(place) {
        setClipsToBounds(true);
        setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
        show();
    }

    size_t place() const {
        return place_;
    }

    protected:
    void traitCollectionDidChange(const TraitCollection &previous) override {
        ImageView::traitCollectionDidChange(previous);
        show();
    }

    private:
    void show() {
        const auto bundle = galleryResourceBundle();
        const bool dark = traitCollection().userInterfaceStyle == UserInterfaceStyle::Dark;
        const auto &place = places.at(place_);
        setImage(bundle ? Image::named(dark ? place.dark : place.light, *bundle) : nullptr);
    }

    size_t place_;
};

// A picture with what is said of it below.
class PlacePage final : public ViewController {
    public:
    PlacePage(size_t place, bool covers) : place_(place), covers_(covers) {
        setTitle(places.at(place).name);
        navigationItem()->setLargeTitleDisplayMode(LargeTitleDisplayMode::Never);
    }

    protected:
    void viewDidLoad() override {
        view()->setBackgroundColor(Color::systemBackground());
        scrollView_ = std::make_shared<ScrollView>();
        scrollView_->setAlwaysBounceVertical(true);
        view()->addSubview(scrollView_);
        picture_ = std::make_shared<Picture>(place_);
        scrollView_->addSubview(picture_);
        name_ = std::make_shared<Label>();
        name_->setText(places.at(place_).name);
        name_->setFont(Font::systemFont(28, FontWeight::Bold));
        scrollView_->addSubview(name_);
        text_ = std::make_shared<Label>();
        text_->setText(
            std::string(places.at(place_).text) +
            " Drag the page down, or towards the back button, to put it back."
        );
        text_->setNumberOfLines(0);
        text_->setTextColor(Color::secondaryLabel());
        scrollView_->addSubview(text_);
        if (covers_) {
            auto configuration = ButtonConfiguration::glass();
            configuration.image = Image::systemNamed("xmark");
            close_ = std::make_shared<Button>();
            close_->setConfiguration(configuration);
            close_->addAction(
                [this](const std::shared_ptr<Control> &) { dismiss(true); }, ControlEvent::TouchUpInside
            );
            view()->addSubview(close_);
        }
    }

    void viewDidLayoutSubviews() override {
        const auto bounds = view()->bounds();
        const auto safe = view()->safeAreaInsets();
        const double width = bounds.size.width;
        const double height = bounds.size.height * 0.55;
        scrollView_->setFrame(bounds);
        picture_->setFrame({0, 0, width, height});
        const double left = safe.left + margin;
        const double inner = std::max(1.0, width - left - safe.right - margin);
        name_->setFrame({left, height + 20, inner, 34});
        const auto size = text_->sizeThatFits({inner, 1000});
        text_->setFrame({left, height + 62, inner, size.height});
        scrollView_->setContentSize({width, height + 62 + size.height + 24});
        if (close_) {
            close_->setFrame({width - 44 - margin - safe.right, safe.top + margin, 44, 44});
        }
    }

    private:
    size_t place_;
    bool covers_;
    std::shared_ptr<ScrollView> scrollView_;
    std::shared_ptr<Picture> picture_;
    std::shared_ptr<Label> name_;
    std::shared_ptr<Label> text_;
    std::shared_ptr<Button> close_;
};

class PlacesPage final : public ViewController {
    public:
    PlacesPage() {
        navigationItem()->setLargeTitleDisplayMode(LargeTitleDisplayMode::Never);
    }

    protected:
    void viewDidLoad() override {
        view()->setBackgroundColor(Color::systemBackground());
        scrollView_ = std::make_shared<ScrollView>();
        scrollView_->setAlwaysBounceVertical(true);
        view()->addSubview(scrollView_);
        for (const bool covers : {false, true}) {
            auto header = std::make_shared<Label>();
            header->setText(covers ? "Full Screen" : "Navigation");
            header->setFont(Font::systemFont(20, FontWeight::Bold));
            scrollView_->addSubview(header);
            headers_.push_back(header);
            for (size_t place = 0; place < places.size(); ++place) {
                auto picture = std::make_shared<Picture>(place);
                picture->setUserInteractionEnabled(true);
                picture->layer()->setCornerRadii({18, 18, 18, 18});
                auto tap = std::make_shared<TapGestureRecognizer>();
                tap->addTarget(std::static_pointer_cast<PlacesPage>(shared_from_this()), &PlacesPage::open);
                picture->addGestureRecognizer(tap);
                scrollView_->addSubview(picture);
                pictures_.push_back(picture);
            }
        }
    }

    void viewDidLayoutSubviews() override {
        const auto bounds = view()->bounds();
        scrollView_->setFrame(bounds);
        const auto safe = view()->safeAreaInsets();
        const double left = safe.left + margin;
        const double inner = std::max(1.0, bounds.size.width - left - safe.right - margin);
        const size_t columns = inner > 560 ? 4 : 2;
        const double width = (inner - gap * static_cast<double>(columns - 1)) / static_cast<double>(columns);
        const double height = width * 1.2;
        double y = margin;
        for (size_t group = 0; group < headers_.size(); ++group) {
            headers_[group]->setFrame({left, y, inner, 26});
            y += 38;
            for (size_t place = 0; place < places.size(); ++place) {
                pictures_[group * places.size() + place]->setFrame(
                    {left + static_cast<double>(place % columns) * (width + gap),
                     y + static_cast<double>(place / columns) * (height + gap),
                     width,
                     height}
                );
            }
            y += static_cast<double>((places.size() + columns - 1) / columns) * (height + gap) + 16;
        }
        scrollView_->setContentSize({bounds.size.width, y});
    }

    private:
    void open(TapGestureRecognizer &tap) {
        const auto picture = std::dynamic_pointer_cast<Picture>(tap.view());
        const bool covers = std::find(pictures_.begin(), pictures_.end(), picture) - pictures_.begin() >=
                            static_cast<std::ptrdiff_t>(places.size());
        const auto page = std::make_shared<PlacePage>(picture->place(), covers);
        page->setPreferredTransition(ZoomTransition{[weak = std::weak_ptr(picture)](ViewController &) {
            return std::static_pointer_cast<View>(weak.lock());
        }});
        if (covers) {
            page->setModalPresentationStyle(PresentationStyle::FullScreen);
            present(page, true);
        } else if (const auto navigation = navigationController()) {
            navigation->pushViewController(page, true);
        }
    }

    std::shared_ptr<ScrollView> scrollView_;
    std::vector<std::shared_ptr<Label>> headers_;
    std::vector<std::shared_ptr<Picture>> pictures_;
};
} // namespace

std::shared_ptr<ViewController> makeZoomTransitionDemoController() {
    return std::make_shared<PlacesPage>();
}
