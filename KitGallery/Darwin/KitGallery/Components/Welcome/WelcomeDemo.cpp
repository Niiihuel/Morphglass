//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Welcome/WelcomeDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Controllers/WelcomeController/WelcomeController.h"
#include "Morphglass/Views/HandwritingView/HandwritingView.h"
#include <algorithm>
#include <array>

namespace {
using namespace morphglass;

// The same picture in both appearances, as a photograph is.
std::shared_ptr<GalleryWallpaperView> makePhotograph(GalleryWallpaper wallpaper) {
    const auto photograph = std::make_shared<GalleryWallpaperView>(wallpaper);
    photograph->setOverrideUserInterfaceStyle(UserInterfaceStyle::Light);
    return photograph;
}

// A word that writes itself over a photograph, and another with each tap.
class Handwriting final : public View {
    public:
    void install() {
        photograph_ = makePhotograph(GalleryWallpaper::Dunes);
        word_ = HandwritingView::create(words[0]);
        addSubview(photograph_);
        addSubview(word_);
        setClipsToBounds(true);
        const auto tap = std::make_shared<TapGestureRecognizer>();
        tap->addTarget(std::static_pointer_cast<Handwriting>(shared_from_this()), &Handwriting::next);
        addGestureRecognizer(tap);
    }

    void next() {
        index_ = (index_ + 1) % words.size();
        word_->setText(words[index_], true);
    }

    protected:
    void layoutSubviews() override {
        const auto size = bounds().size;
        photograph_->setFrame({0, 0, size.width, size.height});
        word_->setLetterHeight(std::min(72.0, size.width * 0.1));
        word_->setFrame({24, 0, size.width - 48, size.height});
    }

    void didMoveToWindow() override {
        View::didMoveToWindow();
        if (window()) {
            word_->write();
        }
    }

    private:
    static constexpr std::array<const char *, 6> words{"hello", "hola", "bonjour", "welcome", "olá", "ciao"};

    std::shared_ptr<GalleryWallpaperView> photograph_;
    std::shared_ptr<HandwritingView> word_;
    size_t index_ = 0;
};

void present(const std::shared_ptr<View> &source) {
    const auto controller = source->viewControllerForAncestor();
    if (!controller || controller->presentedViewController()) {
        return;
    }
    const bool isTouched = source->traitCollection().userInterfaceIdiom != UserInterfaceIdiom::Mac;
    const auto welcome = WelcomeController::create(
        {{"hello", isTouched ? "Swipe up to open" : "Get Started"},
         {"hola", isTouched ? "Desliza para abrir" : "Comenzar"},
         {"bonjour", isTouched ? "Balayer pour ouvrir" : "Commencer"}},
        {}
    );
    welcome->setBackgroundView(makePhotograph(GalleryWallpaper::Sky));
    controller->present(welcome, false);
}
} // namespace

std::shared_ptr<ViewController> makeWelcomeDemo() {
    const auto writing = std::make_shared<Handwriting>();
    writing->install();
    return makeGalleryStage(
        {{.title = "Handwriting", .content = writing},
         GalleryStagePane::column(
             "First Screen", {{makeStageButton("Show", present), galleryStageButtonSize}}
         )}
    );
}
