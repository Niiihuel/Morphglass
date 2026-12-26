//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Controllers/TabBarController/Tab.h"
#include "Morphglass/Controllers/TabBarController/TabBarController.h"
#include <algorithm>
#include <stdexcept>
#include <utility>

namespace morphglass {
Tab::Tab(
    std::string title,
    std::shared_ptr<const Image> image,
    std::string identifier,
    ViewControllerProvider provider
)
    : title_(std::move(title)), image_(std::move(image)), identifier_(std::move(identifier)),
      provider_(std::move(provider)) {
    if (identifier_.empty() || !provider_) {
        throw std::invalid_argument("A tab has an identifier and a provider");
    }
}

Tab::~Tab() = default;

SearchTab::SearchTab(
    ViewControllerProvider provider,
    std::string title,
    std::shared_ptr<const Image> image,
    std::string identifier
)
    : Tab(std::move(title),
          image ? std::move(image) : Image::systemNamed("magnifyingglass"),
          std::move(identifier),
          std::move(provider)) {}

void SearchTab::setAutomaticallyActivatesSearch(bool activates) {
    if (activates != automaticallyActivatesSearch_) {
        automaticallyActivatesSearch_ = activates;
        changed();
    }
}

TabGroup::TabGroup(
    std::string title,
    std::shared_ptr<const Image> image,
    std::string identifier,
    std::vector<std::shared_ptr<Tab>> children
)
    : Tab(std::move(title),
          std::move(image),
          std::move(identifier),
          [](Tab &tab) {
              const auto child = static_cast<const TabGroup &>(tab).selectedChild();
              return child ? child->viewController() : nullptr;
          }),
      children_(std::move(children)) {
    if (children_.empty() || std::ranges::find(children_, nullptr) != children_.end()) {
        throw std::invalid_argument("A group has tabs");
    }
}

std::shared_ptr<Tab> TabGroup::selectedChild() const {
    const auto available = [](const auto &tab) { return tab->isEnabled() && !tab->isHidden(); };
    if (const auto selected = selectedChild_.lock(); selected && available(selected)) {
        return selected;
    }
    const auto first = std::ranges::find_if(children_, available);
    return first == children_.end() ? nullptr : *first;
}

void Tab::setTitle(std::string title) {
    if (title != title_) {
        title_ = std::move(title);
        changed();
    }
}

void Tab::setImage(std::shared_ptr<const Image> image) {
    if (image != image_) {
        image_ = std::move(image);
        changed();
    }
}

void Tab::setBadgeValue(std::optional<std::string> value) {
    badgeValue_ = std::move(value);
    if (const auto owner = owner_.lock()) {
        owner->badgeChanged(*this);
    }
}

void Tab::setEnabled(bool enabled) {
    if (enabled != enabled_) {
        enabled_ = enabled;
        changed();
    }
}

void Tab::setHidden(bool hidden) {
    if (hidden != hidden_) {
        hidden_ = hidden;
        changed();
    }
}

const std::shared_ptr<ViewController> &Tab::viewController() {
    if (!viewController_) {
        viewController_ = provider_(*this);
        if (!viewController_) {
            throw std::logic_error("A tab's provider returned no controller");
        }
    }
    return viewController_;
}

void Tab::changed() {
    if (const auto owner = owner_.lock()) {
        owner->tabsChanged();
    }
}
} // namespace morphglass
