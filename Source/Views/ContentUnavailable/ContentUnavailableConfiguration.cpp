//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/ContentUnavailable/ContentUnavailableConfiguration.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Morphglass/Views/ContentUnavailable/ContentUnavailableView.h"

namespace morphglass {
ContentUnavailableConfiguration ContentUnavailableConfiguration::empty() {
    ContentUnavailableConfiguration result;
    result.imageProperties.preferredSymbolConfiguration = ImageSymbolConfiguration::withPointSize(48);
    result.imageProperties.tintColor = Color::secondaryLabel();
    result.textProperties.font = Font::systemFont(22, FontWeight::Bold);
    result.textProperties.alignment = TextAlignment::Center;
    result.secondaryTextProperties.font = Font::systemFont(15);
    result.secondaryTextProperties.color = Color::secondaryLabel();
    result.secondaryTextProperties.alignment = TextAlignment::Center;
    result.directionalLayoutMargins = {16, 16, 16, 16};
    return result;
}

ContentUnavailableConfiguration ContentUnavailableConfiguration::loading() {
    auto result = empty();
    result.loading_ = true;
    result.imageToTextPadding = 8;
    result.text = Localization::text("Loading…");
    result.textProperties.font = Font::systemFont(15);
    result.textProperties.color = Color::secondaryLabel();
    return result;
}

ContentUnavailableConfiguration ContentUnavailableConfiguration::search(const std::string &query) {
    auto result = empty();
    result.image = Image::systemNamed("magnifyingglass");
    result.text =
        query.empty() ? Localization::text("No Results") : Localization::text("No Results for “%1”", {query});
    result.secondaryText = Localization::text("Check the spelling or try a new search.");
    return result;
}

std::shared_ptr<View> ContentUnavailableConfiguration::makeContentView() const {
    return std::make_shared<ContentUnavailableView>(*this);
}

std::shared_ptr<const ContentConfiguration>
ContentUnavailableConfiguration::updated(const CellConfigurationState &) const {
    return std::make_shared<ContentUnavailableConfiguration>(*this);
}
} // namespace morphglass
