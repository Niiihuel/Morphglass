//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Corners/CornersDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/Slider/Slider.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include <algorithm>
#include <array>
#include <string>

using namespace morphglass;

namespace {
// A panel, a picture in it, and glass on the picture: each as far from the last.
class Nested final : public View {
    public:
    static std::shared_ptr<Nested> create() {
        auto view = std::make_shared<Nested>();
        view->install();
        return view;
    }

    void setGap(double gap) {
        gap_ = gap;
        setNeedsLayout();
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        const double width = std::min(420.0, size.width - 40);
        const double height = size.height - 40;
        panel_->setFrame({(size.width - width) / 2, 20, width, height});
        const lightmorph::Size inner{width - 2 * gap_, height - 2 * gap_};
        picture_->setFrame({gap_, gap_, inner.width, inner.height});
        const double glass = std::max(44.0, inner.height * 0.36);
        glass_->setFrame({gap_, inner.height - gap_ - glass, inner.width - 2 * gap_, glass});
    }

    private:
    void install() {
        panel_->setBackgroundColor(Color::tertiarySystemFill());
        panel_->setCornerConfiguration(CornerConfiguration::corners(56));
        addSubview(panel_);
        picture_->setClipsToBounds(true);
        const auto concentric = CornerRadius::containerConcentric(6);
        picture_->setCornerConfiguration(CornerConfiguration::corners(concentric));
        panel_->addSubview(picture_);
        glass_->setCornerConfiguration(CornerConfiguration::uniformCorners(concentric));
        picture_->addSubview(glass_);
    }

    double gap_ = 14;
    std::shared_ptr<View> panel_ = std::make_shared<View>();
    std::shared_ptr<GalleryWallpaperView> picture_ =
        std::make_shared<GalleryWallpaperView>(GalleryWallpaper::Sunset);
    std::shared_ptr<VisualEffectView> glass_ =
        std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(GlassEffectStyle::Clear));
};

// The same corners at three heights.
class Heights final : public View {
    public:
    static std::shared_ptr<Heights> create(const CornerConfiguration &corners, Color color) {
        auto view = std::make_shared<Heights>();
        for (auto &shape : view->shapes_) {
            shape = std::make_shared<View>();
            shape->setBackgroundColor(color);
            shape->setCornerConfiguration(corners);
            view->addSubview(shape);
        }
        return view;
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        const double width = (size.width - 72) / 3;
        double height = 36;
        for (size_t index = 0; index < shapes_.size(); ++index) {
            shapes_[index]->setFrame(
                {24 + static_cast<double>(index) * (width + 12), (size.height - height) / 2, width, height}
            );
            height += 32;
        }
    }

    private:
    std::array<std::shared_ptr<View>, 3> shapes_;
};
} // namespace

std::vector<GallerySection> cornersDemoSections() {
    const auto nested = Nested::create();
    const auto gap = std::make_shared<Slider>();
    gap->setMinimumValue(0);
    gap->setMaximumValue(40);
    gap->setValue(14);
    gap->addAction(
        [nested](const std::shared_ptr<Control> &control) {
            nested->setGap(std::static_pointer_cast<Slider>(control)->value());
        },
        ControlEvent::ValueChanged
    );
    return {
        {"Concentric",
         {GalleryRow::card(nested, 300), GalleryRow::sample(gap)},
         "Every corner keeps the center of the one around it as they move apart."},
        {"Capsule",
         {GalleryRow::card(Heights::create(CornerConfiguration::capsule(), Color::systemBlue()), 140),
          GalleryRow::card(Heights::create(CornerConfiguration::capsule(24), Color::systemIndigo()), 140)},
         "The second stops at 24 points, and then its sides are straight."},
        {"Each Its Own",
         {GalleryRow::card(
             Heights::create(CornerConfiguration::uniformEdges(24, 6), Color::systemTeal()), 140
         )},
         ""},
    };
}
