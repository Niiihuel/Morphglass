//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/AsyncImageView/AsyncImageViewDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Views/AsyncImageView/AsyncImageView.h"
#include "Morphglass/Views/ContentUnavailable/ContentUnavailableConfiguration.h"

using namespace morphglass;

namespace {
// Stands for the network: it answers after a while, and knows no address but its own.
class Network final : public View {
    public:
    void fetch(const std::string &url, AsyncImageView::Completion completion) {
        std::shared_ptr<const Image> image;
        if (url == "coast") {
            const auto source = std::make_shared<GalleryWallpaperView>();
            source->setWallpaper(GalleryWallpaper::Flowers);
            image = source->image();
        }
        waiting_.push_back({1.2, std::move(image), std::move(completion)});
        timestamp_.reset();
        setNeedsAnimationUpdate();
    }

    protected:
    bool advanceAnimations(double timestamp) override {
        const double elapsed = timestamp_ ? timestamp - *timestamp_ : 0;
        timestamp_ = timestamp;
        auto waiting = std::exchange(waiting_, {});
        for (auto &answer : waiting) {
            answer.delay -= elapsed;
            if (answer.delay <= 0) {
                answer.completion(answer.image);
            } else {
                waiting_.push_back(std::move(answer));
            }
        }
        return !waiting_.empty();
    }

    private:
    struct Answer {
        double delay;
        std::shared_ptr<const Image> image;
        AsyncImageView::Completion completion;
    };

    std::vector<Answer> waiting_;
    std::optional<double> timestamp_;
};
} // namespace

std::shared_ptr<ViewController> makeAsyncImageViewDemo() {
    const auto network = std::make_shared<Network>();
    AsyncImageView::setLoader(
        [weak = std::weak_ptr(network)](const std::string &url, AsyncImageView::Completion completion) {
            if (const auto network = weak.lock()) {
                network->fetch(url, std::move(completion));
            }
        }
    );
    const auto image = AsyncImageView::create();
    image->setPlaceholder(ContentUnavailableConfiguration::loading().makeContentView());
    auto failure = ContentUnavailableConfiguration::empty();
    failure.image = Image::systemNamed("exclamationmark.triangle");
    failure.text = "The Image Did Not Load";
    failure.secondaryText = "There is nothing at that address.";
    image->setFailureView(failure.makeContentView());
    image->addSubview(network);
    image->setURL("coast");
    const auto load = [image](const char *url) {
        return [image, url](const auto &) {
            image->setURL({});
            image->setURL(url);
        };
    };
    image->setClipsToBounds(true);
    image->setCornerConfiguration(CornerConfiguration::corners(24));
    return makeGalleryStage({GalleryStagePane::column(
        {},
        {{image, {360, 240}},
         {makeStageButton("Load Again", load("coast")), galleryStageButtonSize},
         {makeStageButton("Fail", load("nowhere")), galleryStageButtonSize}}
    )});
}
