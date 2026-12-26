//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Interactions/InteractionsDemo.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Interactions/EditMenuInteraction/EditMenuInteraction.h"
#include "Morphglass/Interactions/ToolTipInteraction/ToolTipInteraction.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/Label/Label.h"

using namespace morphglass;

namespace {
class InteractionsDemo final : public ViewController, public EditMenuInteractionDelegate {
    protected:
    void viewDidLoad() override {
        ViewController::viewDidLoad();
        view()->setBackgroundColor(Color::systemGroupedBackground());
        hint_ = label("Tap anywhere for its commands", Color::secondaryLabel());
        result_ = label("Nothing chosen yet", Color::secondaryLabel());
        const std::pair<const char *, const char *> tools[] = {
            {"bold", "Make the text bold"},
            {"italic", "Make the text italic"},
            {"trash", "Move the note to the trash"}
        };
        for (const auto &[symbol, help] : tools) {
            auto button = std::make_shared<Button>(ButtonType::System);
            auto configuration = ButtonConfiguration::glass();
            configuration.image = Image::systemNamed(symbol);
            button->setConfiguration(std::move(configuration));
            button->addInteraction(std::make_shared<ToolTipInteraction>(help));
            view()->addSubview(button);
            tools_.push_back(std::move(button));
        }
        caption_ = label("Rest the pointer on a button for what it does", Color::secondaryLabel());
        menu_ = std::make_shared<EditMenuInteraction>(
            std::static_pointer_cast<InteractionsDemo>(shared_from_this())
        );
        view()->addInteraction(menu_);
        auto tap = std::make_shared<TapGestureRecognizer>();
        tap->addTarget(
            std::static_pointer_cast<InteractionsDemo>(shared_from_this()), &InteractionsDemo::tapped
        );
        view()->addGestureRecognizer(tap);
    }

    void viewDidLayoutSubviews() override {
        const auto size = view()->bounds().size;
        const auto safe = view()->safeAreaInsets();
        const double top = safe.top;
        const double left = safe.left + 20;
        const double width = size.width - safe.left - safe.right - 40;
        double x = left + (width - 3 * 50 - 2 * 12) / 2;
        for (const auto &tool : tools_) {
            tool->setFrame({x, top + 40, 50, 50});
            x += 62;
        }
        caption_->setFrame({left, top + 100, width, 24});
        hint_->setFrame({left, size.height / 2, width, 24});
        result_->setFrame({left, size.height / 2 + 28, width, 24});
    }

    std::shared_ptr<Menu>
    menuForConfiguration(EditMenuInteraction &, const EditMenuConfiguration &) override {
        std::vector<std::shared_ptr<MenuElement>> elements;
        for (const char *title :
             {"Cut", "Copy", "Paste", "Select All", "Look Up", "Translate", "Search Web", "Share…"}) {
            elements.push_back(Action::create(title, [weak = std::weak_ptr(result_), title](auto &) {
                if (const auto label = weak.lock()) {
                    label->setText(title);
                }
            }));
        }
        return Menu::create(std::move(elements));
    }

    private:
    std::shared_ptr<Label> label(const char *text, Color color) {
        auto label = std::make_shared<Label>();
        label->setText(text);
        label->setTextAlignment(TextAlignment::Center);
        label->setTextColor(color);
        view()->addSubview(label);
        return label;
    }

    void tapped(TapGestureRecognizer &gesture) {
        if (const auto point = gesture.locationInView(view())) {
            menu_->presentEditMenu({"", *point});
        }
    }

    std::shared_ptr<EditMenuInteraction> menu_;
    std::vector<std::shared_ptr<Button>> tools_;
    std::shared_ptr<Label> hint_;
    std::shared_ptr<Label> result_;
    std::shared_ptr<Label> caption_;
};
} // namespace

std::shared_ptr<ViewController> makeInteractionsDemo() {
    return std::make_shared<InteractionsDemo>();
}
