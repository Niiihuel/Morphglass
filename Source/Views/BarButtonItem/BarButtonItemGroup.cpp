//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/BarButtonItem/BarButtonItemGroup.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/DeferredMenuElement/DeferredMenuElement.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include <stdexcept>

namespace morphglass {
namespace {
std::vector<std::shared_ptr<MenuElement>>
menuElements(const std::vector<std::shared_ptr<BarButtonItem>> &items) {
    std::vector<std::shared_ptr<MenuElement>> elements;
    for (const auto &item : items) {
        if (item->isSpace() || item->customView()) {
            continue;
        }
        if (item->menuIsPrimary()) {
            elements.push_back(
                Menu::create(
                    item->title(), item->image(), {}, item->menu()->options(), item->menu()->children()
                )
            );
            continue;
        }
        auto action =
            Action::create(item->title(), item->image(), {}, [item](auto &&...) { item->performAction(); });
        if (!item->isEnabled()) {
            action->setAttributes(MenuElementAttributes::Disabled);
        }
        elements.push_back(std::move(action));
    }
    return elements;
}
} // namespace

BarButtonItemGroup::BarButtonItemGroup(
    std::vector<std::shared_ptr<BarButtonItem>> items, std::shared_ptr<BarButtonItem> representativeItem
)
    : items_(std::move(items)), representative_(std::move(representativeItem)),
      hasOwnRepresentative_(representative_ != nullptr) {
    for (const auto &item : items_) {
        if (!item) {
            throw std::invalid_argument("A bar button item must not be null");
        }
    }
    if (!representative_) {
        representative_ = std::make_shared<BarButtonItem>();
        representative_->setImage(Image::systemNamed("ellipsis"));
    }
    if (!representative_->menu() && !representative_->hasAction()) {
        // The items may have changed by the time it opens.
        representative_->setMenu(
            Menu::create({DeferredMenuElement::createUncached(
                [items = items_](const DeferredMenuElement::Completion &completion) {
                    completion(menuElements(items));
                }
            )})
        );
    }
}
} // namespace morphglass
