//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Welcome/WelcomeDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Controllers/WelcomeController/WelcomeController.h"
#include "Morphglass/Views/HandwritingView/HandwritingView.h"
#include "Morphglass/Views/Switch/Switch.h"
#include <algorithm>
#include <array>

namespace {
using namespace morphglass;

constexpr double cardHeight = 260;

// The same picture in both appearances, as a photograph is.
std::shared_ptr<GalleryWallpaperView> makePhotograph(GalleryWallpaper wallpaper) {
    const auto photograph = std::make_shared<GalleryWallpaperView>(wallpaper);
    photograph->setOverrideUserInterfaceStyle(UserInterfaceStyle::Light);
    return photograph;
}

// A word that writes itself over a photograph.
class Handwriting final : public View {
    public:
    void install() {
        photograph_ = makePhotograph(GalleryWallpaper::Dunes);
        word_ = HandwritingView::create(words[0]);
        addSubview(photograph_);
        addSubview(word_);
        setClipsToBounds(true);
    }

    const std::shared_ptr<HandwritingView> &word() const {
        return word_;
    }

    void next() {
        index_ = (index_ + 1) % words.size();
        word_->setText(words[index_], true);
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        return {size.width, cardHeight};
    }

    protected:
    void layoutSubviews() override {
        const auto size = bounds().size;
        photograph_->setFrame({0, 0, size.width, size.height});
        word_->setLetterHeight(std::min(56.0, size.width * 0.08));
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

void present(const View &source, std::vector<WelcomeGreeting> greetings, GalleryWallpaper wallpaper) {
    const auto controller = source.viewControllerForAncestor();
    if (!controller || controller->presentedViewController()) {
        return;
    }
    const auto welcome = WelcomeController::create(std::move(greetings), {});
    welcome->setBackgroundView(makePhotograph(wallpaper));
    controller->present(welcome, false);
}
} // namespace

std::vector<GallerySection> welcomeDemoSections() {
    const auto writing = std::make_shared<Handwriting>();
    writing->install();
    const auto clear = std::make_shared<Switch>();
    clear->addAction(
        [weak = std::weak_ptr(writing)](const std::shared_ptr<Control> &control) {
            if (const auto self = weak.lock()) {
                const bool isOn = std::static_pointer_cast<Switch>(control)->isOn();
                self->word()->setGlassStyle(isOn ? GlassEffectStyle::Clear : GlassEffectStyle::Regular);
            }
        },
        ControlEvent::ValueChanged
    );
    const auto row = [weak = std::weak_ptr(writing)](std::string title, auto action) {
        return GalleryRow::action(std::move(title), [weak, action] {
            if (const auto self = weak.lock()) {
                action(*self);
            }
        });
    };
    return {
        {"Handwriting",
         {GalleryRow::card(writing, cardHeight),
          GalleryRow::value("Clear Glass", clear),
          row("Write It Again", [](Handwriting &self) { self.word()->write(); }),
          row("Start from a Drop", [](Handwriting &self) { self.word()->write(HandwritingStart::Drop); }),
          row("Another Word", [](Handwriting &self) { self.next(); })},
         "Letters of our own, in one line, with accents. An application can also give its own lines."},
        {"The First Screen of an App",
         {row("One Greeting",
              [](Handwriting &self) {
                  present(self, {{"welcome", "Get Started"}}, GalleryWallpaper::Waves);
              }),
          row("In Several Languages",
              [](Handwriting &self) {
                  const bool isTouched = self.traitCollection().userInterfaceIdiom != UserInterfaceIdiom::Mac;
                  present(
                      self,
                      {{"hello", isTouched ? "Swipe up to open" : "Get Started"},
                       {"hola", isTouched ? "Desliza para abrir" : "Comenzar"},
                       {"bonjour", isTouched ? "Balayer pour ouvrir" : "Commencer"},
                       {"olá", isTouched ? "Deslize para abrir" : "Começar"}},
                      GalleryWallpaper::Sky
                  );
              })},
         "Its button, the Return key or a swipe up, on a phone, bring you back here."}
    };
}
