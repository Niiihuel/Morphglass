//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Zooming/ZoomingDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include <algorithm>

using namespace morphglass;

namespace {
// A picture as Photos shows it: whole at first, in the middle, and two taps fill the view with it.
class PhotoView final : public View, public ScrollViewDelegate {
    public:
    static std::shared_ptr<PhotoView> create(const std::string &name) {
        auto view = std::make_shared<PhotoView>();
        view->setClipsToBounds(true);
        view->setCornerConfiguration(CornerConfiguration::corners(24));
        view->scrollView_ = std::make_shared<ScrollView>();
        view->scrollView_->setAlwaysBounceVertical(false);
        view->scrollView_->setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
        view->scrollView_->setDelegate(view);
        view->addSubview(view->scrollView_);
        const auto bundle = galleryResourceBundle();
        const auto image = bundle ? Image::named(name, *bundle) : nullptr;
        view->picture_ = std::make_shared<ImageView>(image);
        view->pictureSize_ = image ? image->size() : lightmorph::Size{4, 3};
        view->scrollView_->addSubview(view->picture_);
        auto tap = std::make_shared<TapGestureRecognizer>();
        tap->setNumberOfTapsRequired(2);
        tap->addTarget(view, &PhotoView::tapped);
        view->addGestureRecognizer(tap);
        return view;
    }

    std::shared_ptr<View> viewForZooming(ScrollView &) override {
        return picture_;
    }

    void scrollViewDidZoom(ScrollView &) override {
        centerPicture();
    }

    // Fills the view, or shows it whole again.
    void toggle(lightmorph::Point point) {
        if (scrollView_->zoomScale() > scrollView_->minimumZoomScale()) {
            scrollView_->setZoomScale(scrollView_->minimumZoomScale(), true);
            return;
        }
        const auto size = bounds().size;
        const auto picture = picture_->bounds().size;
        const double scale = std::max(size.width / picture.width, size.height / picture.height);
        const lightmorph::Size seen{size.width / scale, size.height / scale};
        scrollView_->zoomToRect(
            {point.x - seen.width / 2, point.y - seen.height / 2, seen.width, seen.height}, true
        );
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        if (size == laidOut_ || size.width <= 0 || size.height <= 0) {
            return;
        }
        laidOut_ = size;
        scrollView_->setZoomScale(1);
        scrollView_->setFrame({0, 0, size.width, size.height});
        const double scale = std::min(size.width / pictureSize_.width, size.height / pictureSize_.height);
        const lightmorph::Size fitted{pictureSize_.width * scale, pictureSize_.height * scale};
        picture_->setFrame({0, 0, fitted.width, fitted.height});
        scrollView_->setContentSize(fitted);
        scrollView_->setMinimumZoomScale(1);
        scrollView_->setMaximumZoomScale(6);
        centerPicture();
    }

    private:
    void centerPicture() {
        const auto size = scrollView_->bounds().size;
        const auto content = scrollView_->contentSize();
        const double x = std::max(0.0, (size.width - content.width) / 2);
        const double y = std::max(0.0, (size.height - content.height) / 2);
        scrollView_->setContentInset({y, x, y, x});
    }

    void tapped(TapGestureRecognizer &tap) {
        toggle(tap.locationInView(picture_).value_or(lightmorph::Point{}));
    }

    std::shared_ptr<ScrollView> scrollView_;
    std::shared_ptr<ImageView> picture_;
    lightmorph::Size pictureSize_;
    lightmorph::Size laidOut_;
};
} // namespace

std::shared_ptr<ViewController> makeZoomingDemo() {
    return makeGalleryStage(
        {{.content = PhotoView::create("Wallpapers/CoastLight"),
          .size = lightmorph::Size{540, 360},
          .caption = makeStageCaption("Pinch, or tap twice")}}
    );
}
