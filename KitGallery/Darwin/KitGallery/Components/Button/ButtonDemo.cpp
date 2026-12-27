//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Button/ButtonDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/Button/Button.h"

using namespace morphglass;

namespace {
using Style = ButtonConfiguration::Style;

constexpr lightmorph::Size large{160, 50};

std::shared_ptr<Button> makeButton(Style style, std::string title, const char *symbol = nullptr) {
    auto button = std::make_shared<Button>(ButtonType::System);
    auto configuration = ButtonConfiguration::glass(style);
    configuration.title = std::move(title);
    configuration.contentInsets = {7, 6, 7, 6};
    if (symbol) {
        configuration.image = Image::systemNamed(symbol);
        configuration.imagePlacement = ButtonImagePlacement::Trailing;
        configuration.imagePadding = 8;
    }
    button->setConfiguration(std::move(configuration));
    return button;
}

GalleryStagePane menus() {
    auto sort = makeButton(Style::Glass, "Name");
    sort->setShowsMenuAsPrimaryAction(true);
    sort->setChangesSelectionAsPrimaryAction(true);
    sort->setMenu(Menu::create({Action::create("Name"), Action::create("Date"), Action::create("Size")}));
    auto more = makeButton(Style::Glass, "Actions", "chevron.down");
    more->setShowsMenuAsPrimaryAction(true);
    more->setMenu(
        Menu::create(
            {Action::create("Share", Image::systemNamed("square.and.arrow.up"), {}, {}),
             Action::create("Duplicate", Image::systemNamed("plus.square.on.square"), {}, {}),
             Action::create("Move", Image::systemNamed("folder"), {}, {})}
        )
    );
    // One that does not fit.
    std::vector<std::shared_ptr<MenuElement>> years;
    for (int year = 2027; year > 1970; --year) {
        years.push_back(Action::create(std::to_string(year)));
    }
    auto year = makeButton(Style::Glass, "2027");
    year->setShowsMenuAsPrimaryAction(true);
    year->setChangesSelectionAsPrimaryAction(true);
    year->setMenu(Menu::create(years));
    auto pane = GalleryStagePane::grid("Menus", {sort, more, year}, 2, large);
    pane.photograph = GalleryWallpaper::Sky;
    return pane;
}

GalleryStagePane states() {
    auto follow = makeButton(Style::Tinted, "Follow");
    follow->setChangesSelectionAsPrimaryAction(true);
    follow->setConfigurationUpdateHandler([](auto button) {
        auto configuration = *button->configuration();
        configuration.title = button->isSelected() ? "Following" : "Follow";
        configuration.style = button->isSelected() ? Style::Filled : Style::Tinted;
        button->setConfiguration(std::move(configuration));
    });
    auto disabled = makeButton(Style::Filled, "Disabled");
    disabled->setEnabled(false);
    return GalleryStagePane::grid("States", {follow, disabled}, 2, large);
}
} // namespace

std::shared_ptr<ViewController> makeButtonDemo() {
    auto glass = GalleryStagePane::grid(
        "Glass",
        {makeButton(Style::Glass, "Glass"),
         makeButton(Style::ProminentGlass, "Prominent"),
         makeButton(Style::ClearGlass, "Clear"),
         makeButton(Style::ProminentClearGlass, "Clear Prominent")},
        2,
        large
    );
    glass.photograph = GalleryWallpaper::Sea;
    auto styles = GalleryStagePane::grid(
        "Styles",
        {makeButton(Style::Filled, "Filled"),
         makeButton(Style::Tinted, "Tinted"),
         makeButton(Style::Gray, "Gray"),
         makeButton(Style::Plain, "Plain")},
        2,
        large
    );
    return makeGalleryStage({std::move(glass), std::move(styles), menus(), states()});
}
