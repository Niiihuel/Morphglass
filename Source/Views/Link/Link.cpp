//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/Link/Link.h"
#include "Morphglass/Application/Application.h"
#include "Morphglass/Text/Localization/Localization.h"

namespace morphglass {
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

std::shared_ptr<HelpLink> HelpLink::create(std::string destination) {
    auto link = std::make_shared<HelpLink>();
    ButtonConfiguration configuration;
    configuration.style = ButtonConfiguration::Style::Gray;
    configuration.image = Image::systemNamed(
        "questionmark", ImageSymbolConfiguration::withPointSize(13, ImageSymbolWeight::Semibold)
    );
    configuration.foregroundColor = Color::label();
    configuration.contentInsets = {5, 5, 5, 5};
    configuration.cornerRadius = ButtonConfiguration::capsule;
    link->setConfiguration(std::move(configuration));
    link->setDestination(std::move(destination));
    return link;
}

std::shared_ptr<HelpLink> HelpLink::create(std::function<void()> action) {
    auto link = create(std::string());
    link->setAction([action = std::move(action)](const auto &) { action(); });
    return link;
}

ShareLink::ShareLink() : Button(ButtonType::System) {
    setAction([this](const auto &) {
        ActivityViewController::presentFromView(
            std::make_shared<ActivityViewController>(items_, activities_), *this
        );
    });
}

std::shared_ptr<ShareLink> ShareLink::create(SharedItem item, std::string title) {
    auto link = std::make_shared<ShareLink>();
    ButtonConfiguration configuration;
    configuration.title = title.empty() ? Localization::text("Share…") : std::move(title);
    configuration.image = Image::systemNamed(
        "square.and.arrow.up", ImageSymbolConfiguration::withScale(ImageSymbolScale::Medium)
    );
    configuration.imagePadding = 8;
    configuration.contentInsets = {};
    link->setConfiguration(std::move(configuration));
    link->setItems({std::move(item)});
    return link;
}
} // namespace morphglass
