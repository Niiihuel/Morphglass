//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ContentConfiguration/ContentConfiguration.h"
#include "Morphglass/Views/ListContent/ListContentConfiguration.h"
#include <functional>
#include <optional>
#include <string>

namespace morphglass {
// What a screen shows when it has nothing else: why, and what to do about it.
class ContentUnavailableConfiguration final : public ContentConfiguration {
    public:
    struct ButtonProperties {
        ButtonConfiguration configuration;
        std::function<void()> action;
    };

    static ContentUnavailableConfiguration empty();

    // An activity indicator over "Loading…".
    static ContentUnavailableConfiguration loading();

    // No results, for the query when there is one.
    static ContentUnavailableConfiguration search(const std::string &query = {});

    std::shared_ptr<const Image> image;
    std::optional<std::string> text;
    std::optional<std::string> secondaryText;
    // Shown when they have a title or an image.
    ButtonProperties button;
    ButtonProperties secondaryButton;

    ListContentImageProperties imageProperties;
    ListContentTextProperties textProperties;
    ListContentTextProperties secondaryTextProperties;

    DirectionalEdgeInsets directionalLayoutMargins;
    double imageToTextPadding = 17;
    double textToSecondaryTextPadding = 3;
    double textToButtonPadding = 20;
    double buttonToSecondaryButtonPadding = 8;

    bool showsActivityIndicator() const {
        return loading_;
    }

    std::shared_ptr<View> makeContentView() const override;

    std::shared_ptr<const ContentConfiguration> updated(const CellConfigurationState &state) const override;

    private:
    bool loading_ = false;
};
} // namespace morphglass
