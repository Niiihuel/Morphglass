//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Views/Link/Link.h"
#include "UiUi/Application/Application.h"

namespace uiui {
std::shared_ptr<Link> Link::create(std::string title, std::string destination) {
    auto link = std::make_shared<Link>();
    ButtonConfiguration configuration;
    configuration.title = std::move(title);
    configuration.contentInsets = {};
    link->setConfiguration(std::move(configuration));
    link->setDestination(std::move(destination));
    return link;
}

Link::Link() : Button(ButtonType::System) {
    setAction([this](const std::shared_ptr<Control> &) { Application::openURL(destination_); });
}
} // namespace uiui
