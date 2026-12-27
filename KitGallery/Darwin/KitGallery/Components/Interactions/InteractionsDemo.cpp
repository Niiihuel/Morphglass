//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Interactions/InteractionsDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Interactions/EditMenuInteraction/EditMenuInteraction.h"
#include "Morphglass/Interactions/ToolTipInteraction/ToolTipInteraction.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/Button/Button.h"

using namespace morphglass;

namespace {
// A word that is selected, with its commands over it.
class SelectedWord final : public View, public EditMenuInteractionDelegate {
    public:
    void install(const std::shared_ptr<Label> &caption) {
        caption_ = caption;
        setBackgroundColor(Color::systemBlue().withAlphaComponent(0.2f));
        layer()->setCornerRadius(4);
        word_ = std::make_shared<Label>();
        word_->setText("Selection");
        word_->setFont(Font::systemFont(44, FontWeight::Semibold));
        word_->setTextAlignment(TextAlignment::Center);
        addSubview(word_);
        const auto self = std::static_pointer_cast<SelectedWord>(shared_from_this());
        menu_ = std::make_shared<EditMenuInteraction>(self);
        addInteraction(menu_);
        const auto tap = std::make_shared<TapGestureRecognizer>();
        tap->addTarget(self, &SelectedWord::tapped);
        addGestureRecognizer(tap);
    }

    std::shared_ptr<Menu>
    menuForConfiguration(EditMenuInteraction &, const EditMenuConfiguration &) override {
        std::vector<std::shared_ptr<MenuElement>> elements;
        for (const char *title : {"Cut", "Copy", "Paste", "Look Up", "Translate", "Share…"}) {
            elements.push_back(Action::create(title, [weak = caption_, title](Action &) {
                if (const auto caption = weak.lock()) {
                    caption->setText(title);
                }
            }));
        }
        return Menu::create(std::move(elements));
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        word_->setFrame(bounds());
    }

    private:
    void tapped(TapGestureRecognizer &) {
        menu_->presentEditMenu({"", {bounds().size.width / 2, 0}});
    }

    std::shared_ptr<EditMenuInteraction> menu_;
    std::shared_ptr<Label> word_;
    std::weak_ptr<Label> caption_;
};

GalleryStagePane toolTips() {
    std::vector<std::shared_ptr<View>> tools;
    for (const auto &[symbol, help] :
         {std::pair{"bold", "Make the text bold"},
          std::pair{"italic", "Make the text italic"},
          std::pair{"trash", "Move the note to the trash"}}) {
        auto button = std::make_shared<Button>(ButtonType::System);
        auto configuration = ButtonConfiguration::glass();
        configuration.image = Image::systemNamed(symbol);
        button->setConfiguration(std::move(configuration));
        button->addInteraction(std::make_shared<ToolTipInteraction>(help));
        tools.push_back(std::move(button));
    }
    auto pane = GalleryStagePane::grid("Tool Tips", std::move(tools), 3, {56, 56});
    pane.caption = makeStageCaption("Rest the pointer on a button");
    return pane;
}
} // namespace

std::shared_ptr<ViewController> makeInteractionsDemo() {
    const auto caption = makeStageCaption("Tap the word");
    const auto word = std::make_shared<SelectedWord>();
    word->install(caption);
    return makeGalleryStage(
        {{.title = "Edit Menu", .content = word, .size = lightmorph::Size{218, 60}, .caption = caption},
         toolTips()}
    );
}
