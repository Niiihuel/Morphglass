//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Controllers/TabBarController/Tab.h"
#include "UiUi/Controllers/TabBarController/TabBarController.h"
#include <stdexcept>
#include <utility>

namespace uiui {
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
} // namespace uiui
