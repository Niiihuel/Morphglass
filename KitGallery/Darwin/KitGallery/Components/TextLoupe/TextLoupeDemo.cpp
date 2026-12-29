//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/TextLoupe/TextLoupeDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Gestures/LongPressGestureRecognizer/LongPressGestureRecognizer.h"
#include "Morphglass/Interactions/TextLoupeSession/TextLoupeSession.h"

using namespace morphglass;

namespace {
// Holds a loupe over it while it is pressed.
class Magnified final : public View {
    public:
    static std::shared_ptr<Magnified> create(std::shared_ptr<View> content) {
        auto view = std::make_shared<Magnified>();
        view->content_ = std::move(content);
        view->addSubview(view->content_);
        auto press = std::make_shared<LongPressGestureRecognizer>();
        press->setMinimumPressDuration(0);
        press->setAllowableMovement(1e6);
        press->addTarget(view, &Magnified::pressed);
        view->addGestureRecognizer(press);
        return view;
    }

    void pressed(LongPressGestureRecognizer &press) {
        const auto point = press.locationInView(shared_from_this()).value_or(lightmorph::Point{});
        if (press.state() == GestureState::Began) {
            session_ = TextLoupeSession::begin(point, shared_from_this());
        } else if (press.state() == GestureState::Changed && session_) {
            session_->moveTo(point);
        } else if (press.state() != GestureState::Possible) {
            session_.reset();
        }
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        content_->setFrame({0, 0, bounds().size.width, bounds().size.height});
    }

    private:
    std::shared_ptr<View> content_;
    std::shared_ptr<TextLoupeSession> session_;
};
} // namespace

std::shared_ptr<ViewController> makeTextLoupeDemo() {
    const auto photograph = std::make_shared<GalleryWallpaperView>(GalleryWallpaper::Dunes);
    photograph->setClipsToBounds(true);
    photograph->setCornerConfiguration(CornerConfiguration::corners(24));
    return makeGalleryStage(
        {{.content = Magnified::create(photograph),
          .size = lightmorph::Size{520, 300},
          .caption = makeStageCaption("Press and drag")}}
    );
}
