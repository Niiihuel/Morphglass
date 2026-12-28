//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Views/ListContent/ListContentConfiguration.h"
#include "Source/Application/Internal/TelevisionMeasures.h"
#include "Source/Views/CollectionViewList/Internal/ListLayoutSection.h"
#include "Morphglass/Views/ListContent/ListContentView.h"
#include <utility>

namespace morphglass {
namespace {
ListContentTextProperties makeTextProperties(Font font, Color color, size_t lines = 0) {
    ListContentTextProperties properties;
    properties.font = std::move(font);
    properties.color = std::move(color);
    properties.numberOfLines = lines;
    return properties;
}

ListContentTextProperties sidebarText(Font font, Color color) {
    auto properties = makeTextProperties(std::move(font), std::move(color), 1);
    properties.adjustsFontSizeToFitWidth = true;
    properties.minimumScaleFactor = 0.9;
    return properties;
}

Font style(FontTextStyle textStyle) {
    return Font::preferredFont(textStyle);
}
} // namespace

// Default list content configurations.
ListContentConfiguration ListContentConfiguration::cell() {
    ListContentConfiguration configuration;
    configuration.directionalLayoutMargins = {15, 16, 15, 8};
    configuration.textProperties = makeTextProperties(style(FontTextStyle::Body), Color::label());
    configuration.secondaryTextProperties =
        makeTextProperties(style(FontTextStyle::Subheadline), Color::secondaryLabel());
    configuration.minimumHeightStyle_ = MinimumHeight::Row;
    configuration.style_ = Style::Cell;
    return configuration;
}

ListContentConfiguration ListContentConfiguration::subtitleCell() {
    auto configuration = cell();
    configuration.style_ = Style::Subtitle;
    configuration.textToSecondaryTextVerticalPadding = 0;
    return configuration;
}

ListContentConfiguration ListContentConfiguration::valueCell() {
    auto configuration = cell();
    configuration.style_ = Style::Value;
    configuration.secondaryTextProperties =
        makeTextProperties(style(FontTextStyle::Body), Color::secondaryLabel());
    configuration.prefersSideBySideTextAndSecondaryText = true;
    return configuration;
}

ListContentConfiguration ListContentConfiguration::sidebarCell() {
    ListContentConfiguration configuration;
    configuration.directionalLayoutMargins = {11, 8, 11, 8};
    configuration.imageToTextPadding = 10;
    configuration.textProperties = sidebarText(style(FontTextStyle::Body), Color::label());
    configuration.secondaryTextProperties =
        sidebarText(style(FontTextStyle::Footnote), Color::secondaryLabel());
    configuration.minimumHeightStyle_ = MinimumHeight::SidebarRow;
    configuration.style_ = Style::SidebarCell;
    return configuration;
}

ListContentConfiguration ListContentConfiguration::sidebarSubtitleCell() {
    auto configuration = sidebarCell();
    configuration.directionalLayoutMargins = {4, 8, 4, 8};
    configuration.textToSecondaryTextVerticalPadding = 0;
    return configuration;
}

ListContentConfiguration ListContentConfiguration::accompaniedSidebarCell() {
    return sidebarCell();
}

ListContentConfiguration ListContentConfiguration::accompaniedSidebarSubtitleCell() {
    return sidebarSubtitleCell();
}

ListContentConfiguration ListContentConfiguration::header() {
    ListContentConfiguration configuration;
    configuration.directionalLayoutMargins = {10, 8, 10, 8};
    configuration.textProperties =
        makeTextProperties(style(FontTextStyle::Headline), Color::secondaryLabel());
    configuration.secondaryTextProperties = configuration.textProperties;
    configuration.style_ = Style::Header;
    return configuration;
}

ListContentConfiguration ListContentConfiguration::footer() {
    ListContentConfiguration configuration;
    configuration.directionalLayoutMargins = {8, 8, 6, 8};
    configuration.textProperties =
        makeTextProperties(style(FontTextStyle::Footnote).withTightLeading(), Color::secondaryLabel());
    configuration.secondaryTextProperties = configuration.textProperties;
    configuration.style_ = Style::Footer;
    return configuration;
}

ListContentConfiguration ListContentConfiguration::plainHeader() {
    return header();
}

ListContentConfiguration ListContentConfiguration::plainFooter() {
    return footer();
}

ListContentConfiguration ListContentConfiguration::groupedHeader() {
    return header();
}

ListContentConfiguration ListContentConfiguration::groupedFooter() {
    return footer();
}

ListContentConfiguration ListContentConfiguration::sidebarHeader() {
    auto configuration = sidebarCell();
    configuration.textProperties =
        sidebarText(style(FontTextStyle::Body).withWeight(FontWeight::Medium), Color::secondaryLabel());
    return configuration;
}

ListContentConfiguration ListContentConfiguration::prominentInsetGroupedHeader() {
    ListContentConfiguration configuration;
    configuration.directionalLayoutMargins = {10, 3, 10, 3};
    configuration.textProperties =
        makeTextProperties(style(FontTextStyle::Title3).withWeight(FontWeight::Semibold), Color::label());
    configuration.secondaryTextProperties =
        makeTextProperties(style(FontTextStyle::Subheadline), Color::secondaryLabel());
    return configuration;
}

ListContentConfiguration ListContentConfiguration::extraProminentInsetGroupedHeader() {
    auto configuration = prominentInsetGroupedHeader();
    configuration.textProperties.font = style(FontTextStyle::Title2).withWeight(FontWeight::Bold);
    return configuration;
}

double ListContentConfiguration::minimumHeight(const TraitCollection &traits) const {
    switch (minimumHeightStyle_) {
        case MinimumHeight::None:
            return 0;
        case MinimumHeight::Row:
            return detail::list::defaultRowHeight(CollectionLayoutListAppearance::InsetGrouped, traits);
        case MinimumHeight::SidebarRow:
            return detail::list::defaultRowHeight(CollectionLayoutListAppearance::Sidebar, traits);
    }
    return 0;
}

void ListContentConfiguration::adaptToSidebar() {
    ListContentConfiguration from;
    ListContentConfiguration to;
    switch (style_) {
        case Style::Other:
        case Style::SidebarCell:
        case Style::Header:
        case Style::Footer:
            return;
        case Style::Cell:
            from = cell();
            to = sidebarCell();
            break;
        case Style::Subtitle:
            from = subtitleCell();
            to = sidebarSubtitleCell();
            break;
        case Style::Value:
            from = to = valueCell();
            to.directionalLayoutMargins.leading = 8;
            to.imageToTextPadding = 10;
            break;
    }
    replaceDefaults(from, to);
    style_ = to.style_ == Style::SidebarCell ? Style::SidebarCell : Style::Other;
}

void ListContentConfiguration::adaptToTelevision() {
    ListContentConfiguration from;
    const auto faint = Color::tertiaryLabel();
    switch (style_) {
        case Style::Other:
            return;
        case Style::Cell:
        case Style::Subtitle:
        case Style::Value: {
            from = style_ == Style::Cell ? cell() : style_ == Style::Subtitle ? subtitleCell() : valueCell();
            auto to = from;
            const bool twoLines = style_ != Style::Value && (secondaryText || secondaryAttributedText);
            to.directionalLayoutMargins =
                twoLines ? DirectionalEdgeInsets{16, 20, 18, 20} : DirectionalEdgeInsets{10, 20, 10, 20};
            to.imageToTextPadding = 15;
            to.textToSecondaryTextVerticalPadding = 3;
            to.textProperties.font = style(FontTextStyle::Headline);
            to.secondaryTextProperties.color = faint;
            to.secondaryTextProperties.font =
                style_ == Style::Value ? style(FontTextStyle::Headline).withWeight(FontWeight::Regular)
                                       : style(FontTextStyle::Callout);
            replaceDefaults(from, to);
            break;
        }
        case Style::SidebarCell: {
            from = sidebarCell();
            auto to = from;
            to.directionalLayoutMargins = {10, 20, 10, 20};
            to.imageToTextPadding = 15;
            to.textProperties.font = style(FontTextStyle::Caption1);
            to.secondaryTextProperties.font = style(FontTextStyle::Caption2);
            to.secondaryTextProperties.color = faint;
            replaceDefaults(from, to);
            break;
        }
        case Style::Header: {
            from = header();
            auto to = from;
            to.directionalLayoutMargins = {8, 20, 15, 20};
            to.textProperties =
                makeTextProperties(style(FontTextStyle::Body).withWeight(FontWeight::Bold), faint);
            to.secondaryTextProperties = to.textProperties;
            replaceDefaults(from, to);
            break;
        }
        case Style::Footer: {
            from = footer();
            auto to = from;
            to.directionalLayoutMargins = {0, 20, 0, 20};
            to.textProperties = makeTextProperties(style(FontTextStyle::Body), faint);
            to.secondaryTextProperties = to.textProperties;
            replaceDefaults(from, to);
            break;
        }
    }
    style_ = Style::Other;
}

void ListContentConfiguration::replaceDefaults(
    const ListContentConfiguration &from, const ListContentConfiguration &to
) {
    const auto take = [&](auto ListContentConfiguration::*property) {
        if (this->*property == from.*property) {
            this->*property = to.*property;
        }
    };
    take(&ListContentConfiguration::textProperties);
    take(&ListContentConfiguration::secondaryTextProperties);
    take(&ListContentConfiguration::directionalLayoutMargins);
    take(&ListContentConfiguration::imageToTextPadding);
    take(&ListContentConfiguration::textToSecondaryTextVerticalPadding);
    take(&ListContentConfiguration::minimumHeightStyle_);
}

double ListContentConfiguration::standardImageWidth() const {
    return minimumHeightStyle_ == MinimumHeight::SidebarRow ? 28 : 24;
}

std::shared_ptr<View> ListContentConfiguration::makeContentView() const {
    auto view = std::make_shared<ListContentView>(*this);
    view->setConfiguration(std::make_shared<ListContentConfiguration>(*this));
    return view;
}

std::shared_ptr<const ContentConfiguration>
ListContentConfiguration::updated(const CellConfigurationState &state) const {
    auto result = std::make_shared<ListContentConfiguration>(*this);
    result->isEmphasized = state.isDesktopDropTarget();
    if (state.isInSidebar) {
        result->adaptToSidebar();
    }
    if (detail::isTelevision(state.traitCollection)) {
        result->adaptToTelevision();
        return result;
    }
    if (state.isSelectedInTabletSidebar()) {
        result->isEmphasized = true;
        result->textProperties.font = result->textProperties.font.withWeight(FontWeight::Medium);
    }
    return result;
}
} // namespace morphglass
