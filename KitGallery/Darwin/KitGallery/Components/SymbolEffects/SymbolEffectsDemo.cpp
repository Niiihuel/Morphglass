//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/SymbolEffects/SymbolEffectsDemo.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/StackView/StackView.h"

using namespace morphglass;

namespace {
std::shared_ptr<const Image> symbol(const char *name) {
    return Image::systemNamed(name, ImageSymbolConfiguration::withPointSize(34));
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
        label->setFont(Font::preferredFont(FontTextStyle::Caption1));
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
std::shared_ptr<View> row(const std::vector<Sample> &samples) {
    auto stack = std::make_shared<StackView>();
    stack->setDistribution(StackViewDistribution::FillEqually);
    stack->setLayoutMargins({16, 8, 14, 8});
    stack->setLayoutMarginsRelativeArrangement(true);
    for (const auto &sample : samples) {
        auto item = std::make_shared<Item>();
        item->create(sample);
        stack->addArrangedSubview(item);
    }
    return stack;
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

std::vector<GallerySection> symbolEffectsDemoSections() {
    using Wiggle = SymbolEffect::Wiggle;
    return {
        {"Once",
         {GalleryRow::card(
             row(
                 {{"Bounce", "heart.fill", once(SymbolEffect::bounce())},
                  {"Bounce Down", "star", once(SymbolEffect::bounce(SymbolEffectDirection::Down))},
                  {"Wiggle", "bell.fill", once(SymbolEffect::wiggle())},
                  {"Wiggle Up", "arrow.up.arrow.down", once(SymbolEffect::wiggle(Wiggle::Up))},
                  {"Rotate",
                   "gearshape",
                   [](ImageView &view) { view.addSymbolEffect(SymbolEffect::rotate(), {.repeatCount = 1}); }}}
             ),
             100
         )},
         "Press a symbol."},
        {"Until Pressed Again",
         {GalleryRow::card(
             row(
                 {{"Pulse", "location.fill", toggled(SymbolEffect::pulse())},
                  {"Breathe", "drop.halffull", toggled(SymbolEffect::breathe())},
                  {"Rotate", "arrow.clockwise", toggled(SymbolEffect::rotate())},
                  {"Scale", "hand.tap", toggled(SymbolEffect::scale())},
                  {"Disappear", "sun.max.fill", toggled(SymbolEffect::disappear())}}
             ),
             100
         )},
         "It ends the time it is playing."},
        {"Variable Color",
         {GalleryRow::card(
             row(
                 {{"Iterative", "wifi", toggled(SymbolEffect::variableColor(false))},
                  {"Cumulative", "wifi", toggled(SymbolEffect::variableColor(true))},
                  {"Reversing", "wifi", toggled(SymbolEffect::variableColor(true, true))},
                  {"Hiding", "speaker.wave.3.fill", toggled(SymbolEffect::variableColor(true, false, true))},
                  {"Ellipsis", "ellipsis", toggled(SymbolEffect::variableColor(false, true))}}
             ),
             100
         )},
         "The parts of a symbol light up one after the other."},
        {"Replace",
         {GalleryRow::card(
             row(
                 {{"Down Up",
                   "play.fill",
                   replaced("play.fill", "speaker.fill", SymbolReplaceTransition::DownUp)},
                  {"Up Up", "star", replaced("star", "heart", SymbolReplaceTransition::UpUp)},
                  {"Off Up",
                   "plus.circle.fill",
                   replaced("plus.circle.fill", "minus.circle.fill", SymbolReplaceTransition::OffUp)}}
             ),
             100
         )},
         ""}
    };
}
