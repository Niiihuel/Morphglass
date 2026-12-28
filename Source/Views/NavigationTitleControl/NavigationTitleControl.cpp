//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/NavigationTitleControl/NavigationTitleControl.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/NavigationBar/NavigationBar.h"
#include <algorithm>
#include <limits>

namespace morphglass {
namespace {
constexpr double height = 36;
constexpr double indicatorSide = 18;
constexpr double indicatorGap = 6;
constexpr double inset = 12;
constexpr double minimumFieldWidth = 180;

ButtonConfiguration configurationWithTitle(const std::string &title, bool hasMenu) {
    ButtonConfiguration configuration;
    configuration.title = title;
    configuration.titleFont = Font::systemFont(17, FontWeight::Semibold);
    configuration.foregroundColor = Color::label();
    configuration.contentInsets = {0, inset, 0, inset + (hasMenu ? indicatorSide + indicatorGap : 0)};
    return configuration;
}
} // namespace

std::shared_ptr<NavigationTitleControl>
NavigationTitleControl::create(std::string title, std::shared_ptr<Menu> menu, RenameHandler rename) {
    std::shared_ptr<NavigationTitleControl> control(new NavigationTitleControl());
    control->title_ = std::move(title);
    control->rename_ = std::move(rename);
    control->install(std::move(menu));
    return control;
}

void NavigationTitleControl::install(std::shared_ptr<Menu> menu) {
    const auto weak = std::weak_ptr(std::static_pointer_cast<NavigationTitleControl>(shared_from_this()));
    button_ = std::make_shared<Button>(ButtonType::System);
    addSubview(button_);
    if (rename_) {
        auto elements = menu ? menu->children() : std::vector<std::shared_ptr<MenuElement>>();
        elements.push_back(
            Menu::create(
                {},
                nullptr,
                {},
                MenuOptions::DisplayInline,
                {morphglass::Action::create(
                    Localization::text("Rename"),
                    Image::systemNamed("pencil"),
                    {},
                    [weak](morphglass::Action &) {
                        if (const auto self = weak.lock()) {
                            self->beginRenaming();
                        }
                    }
                )}
            )
        );
        menu = Menu::create(std::move(elements));
    }
    if (menu) {
        hasMenu_ = true;
        button_->setMenu(std::move(menu));
        button_->setShowsMenuAsPrimaryAction(true);
        indicator_ = std::make_shared<View>();
        indicator_->setUserInteractionEnabled(false);
        indicator_->setBackgroundColor(Color::tertiarySystemFill());
        indicator_->layer()->setCornerRadius(indicatorSide / 2);
        chevron_ = std::make_shared<ImageView>();
        chevron_->setImage(
            Image::systemNamed(
                "chevron.down", ImageSymbolConfiguration::withPointSize(9, ImageSymbolWeight::Bold)
            )
        );
        chevron_->setTintColor(Color::secondaryLabel());
        indicator_->addSubview(chevron_);
        // In the button, so that it goes into the menu with the title.
        button_->addSubview(indicator_);
    }
    field_ = std::make_shared<TextField>();
    field_->setFont(Font::systemFont(17, FontWeight::Semibold));
    field_->setTextAlignment(TextAlignment::Center);
    field_->setBackgroundColor(Color::tertiarySystemFill());
    field_->layer()->setCornerRadius(height / 2);
    field_->setHidden(true);
    field_->addAction([this](const auto &) { endRenaming(true); }, ControlEvent::EditingDidEndOnExit);
    field_->addAction([this](const auto &) { endRenaming(true); }, ControlEvent::EditingDidEnd);
    field_->addAction([this](const auto &) { sizeDidChange(); }, ControlEvent::EditingChanged);
    addSubview(field_);
    setTitle(title_);
}

void NavigationTitleControl::setTitle(std::string title) {
    title_ = std::move(title);
    button_->setConfiguration(configurationWithTitle(title_, hasMenu_));
    setNeedsLayout();
    sizeDidChange();
}

void NavigationTitleControl::sizeDidChange() {
    // The bar centers its title some views above.
    for (auto parent = superview(); parent; parent = parent->superview()) {
        parent->setNeedsLayout();
        if (std::dynamic_pointer_cast<NavigationBar>(parent)) {
            break;
        }
    }
}

lightmorph::Size NavigationTitleControl::sizeThatFits(lightmorph::Size size) const {
    double width = button_->sizeThatFits({std::numeric_limits<double>::max(), height}).width;
    if (renaming_) {
        width = std::max(minimumFieldWidth, field_->sizeThatFits({0, height}).width + 2 * inset);
    }
    return {size.width > 0 ? std::min(size.width, width) : width, height};
}

void NavigationTitleControl::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    button_->setFrame({0, 0, size.width, size.height});
    field_->setFrame({0, 0, size.width, size.height});
    if (indicator_) {
        const bool reversed =
            effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
        const double x = size.width - inset - indicatorSide;
        indicator_->setFrame(
            {reversed ? inset : x, (size.height - indicatorSide) / 2, indicatorSide, indicatorSide}
        );
        const auto symbol = chevron_->sizeThatFits({indicatorSide, indicatorSide});
        chevron_->setFrame(
            {(indicatorSide - symbol.width) / 2,
             (indicatorSide - symbol.height) / 2,
             symbol.width,
             symbol.height}
        );
    }
}

void NavigationTitleControl::beginRenaming() {
    if (renaming_ || !rename_) {
        return;
    }
    renaming_ = true;
    field_->setText(title_);
    field_->setHidden(false);
    button_->setHidden(true);
    sizeDidChange();
    if (field_->becomeFirstResponder()) {
        field_->setSelectedTextRange({0, std::numeric_limits<size_t>::max()});
    }
}

void NavigationTitleControl::endRenaming(bool keeps) {
    if (!std::exchange(renaming_, false)) {
        return;
    }
    const std::string text(field_->text());
    field_->setHidden(true);
    button_->setHidden(false);
    field_->resignFirstResponder();
    const bool changes = keeps && !text.empty() && text != title_;
    setTitle(changes ? text : title_);
    if (changes) {
        rename_(title_);
    }
}

bool NavigationTitleControl::handleKeyEvent(const KeyEvent &event) {
    if (renaming_ && event.pressed && event.key == Key::Escape) {
        endRenaming(false);
        return true;
    }
    return View::handleKeyEvent(event);
}

std::shared_ptr<RenameButton> RenameButton::create(const std::shared_ptr<NavigationTitleControl> &title) {
    auto button = std::make_shared<RenameButton>();
    ButtonConfiguration configuration;
    configuration.title = Localization::text("Rename");
    configuration.image =
        Image::systemNamed("pencil", ImageSymbolConfiguration::withScale(ImageSymbolScale::Medium));
    configuration.imagePadding = 8;
    configuration.contentInsets = {};
    button->setConfiguration(std::move(configuration));
    button->setAction([weak = std::weak_ptr(title)](const auto &) {
        if (const auto control = weak.lock()) {
            control->beginRenaming();
        }
    });
    return button;
}
} // namespace morphglass
