//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/SymbolEffects/SymbolEffectsDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/StackView/StackView.h"

using namespace morphglass;

namespace {
std::shared_ptr<const Image> symbol(const char *name) {
    return Image::systemNamed(name, ImageSymbolConfiguration::withPointSize(44));
}

struct Sample {
    const char *title;
    const char *symbol;
    std::function<void(ImageView &)> play;
};

// A symbol over its name.
class Item final : public StackView {
    public:
    void create(const Sample &sample) {
        play_ = sample.play;
        image_ = std::make_shared<ImageView>(symbol(sample.symbol));
        image_->setContentGravity(lightmorph::ContentGravity::Center);
        auto label = std::make_shared<Label>();
        label->setText(sample.title);
        label->setFont(Font::preferredFont(FontTextStyle::Footnote));
        label->setTextColor(Color::secondaryLabel());
        label->setTextAlignment(TextAlignment::Center);
        setAxis(Axis::Vertical);
        setSpacing(8);
        addArrangedSubview(image_);
        addArrangedSubview(label);
        auto tap = std::make_shared<TapGestureRecognizer>();
        tap->addTarget(std::static_pointer_cast<Item>(View::shared_from_this()), &Item::tapped);
        addGestureRecognizer(tap);
    }

    private:
    void tapped(TapGestureRecognizer &) {
        play_(*image_);
    }

    std::shared_ptr<ImageView> image_;
    std::function<void(ImageView &)> play_;
};

// Symbols in a row, each with its name, that play their effect when they are pressed.
GalleryStagePane row(std::string title, const std::vector<Sample> &samples) {
    auto stack = std::make_shared<StackView>();
    stack->setDistribution(StackViewDistribution::FillEqually);
    for (const auto &sample : samples) {
        auto item = std::make_shared<Item>();
        item->create(sample);
        stack->addArrangedSubview(item);
    }
    return {
        .title = std::move(title),
        .content = stack,
        .size = lightmorph::Size{360, 90},
        .caption = makeStageCaption("Tap a symbol")
    };
}

std::function<void(ImageView &)> once(SymbolEffect effect) {
    return [effect](ImageView &view) { view.addSymbolEffect(effect); };
}

std::function<void(ImageView &)> toggled(SymbolEffect effect) {
    return [effect, on = false](ImageView &view) mutable {
        on = !on;
        if (on) {
            view.addSymbolEffect(effect);
        } else {
            view.removeSymbolEffect(effect.kind);
        }
    };
}

std::function<void(ImageView &)>
replaced(const char *first, const char *second, SymbolReplaceTransition transition) {
    return [first, second, transition, changed = false](ImageView &view) mutable {
        changed = !changed;
        view.setSymbolImage(symbol(changed ? second : first), transition);
    };
}
} // namespace

std::shared_ptr<ViewController> makeSymbolEffectsDemo() {
    using Replace = SymbolReplaceTransition;
    return makeGalleryStage(
        {row("Once",
             {{"Bounce", "heart.fill", once(SymbolEffect::bounce())},
              {"Wiggle", "bell.fill", once(SymbolEffect::wiggle())},
              {"Rotate",
               "gearshape",
               [](ImageView &view) { view.addSymbolEffect(SymbolEffect::rotate(), {.repeatCount = 1}); }}}),
         row("Repeat",
             {{"Pulse", "location.fill", toggled(SymbolEffect::pulse())},
              {"Breathe", "drop.halffull", toggled(SymbolEffect::breathe())},
              {"Disappear", "sun.max.fill", toggled(SymbolEffect::disappear())}}),
         row("Color",
             {{"Iterative", "wifi", toggled(SymbolEffect::variableColor(false))},
              {"Cumulative", "speaker.wave.3.fill", toggled(SymbolEffect::variableColor(true))},
              {"Reversing", "ellipsis", toggled(SymbolEffect::variableColor(false, true))}}),
         row("Replace",
             {{"Down Up", "play.fill", replaced("play.fill", "speaker.fill", Replace::DownUp)},
              {"Up Up", "star", replaced("star", "heart", Replace::UpUp)},
              {"Off Up",
               "plus.circle.fill",
               replaced("plus.circle.fill", "minus.circle.fill", Replace::OffUp)}})}
    );
}
