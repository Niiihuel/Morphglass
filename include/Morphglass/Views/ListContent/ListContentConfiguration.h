//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include "Morphglass/Images/ImageConfiguration.h"
#include "Morphglass/Text/AttributedString/AttributedString.h"
#include "Morphglass/Views/ContentConfiguration/ContentConfiguration.h"
#include "Morphglass/Views/View/Axis.h"
#include "Morphglass/Views/View/EdgeInsets.h"
#include <optional>
#include <string>

namespace morphglass {
// Typography, color, and line-breaking properties for text in a list content view.
struct ListContentTextProperties {
    Font font;
    Color color = Color::label();
    TextAlignment alignment = TextAlignment::Natural;
    LineBreakMode lineBreakMode = LineBreakMode::TruncatingTail;
    // Zero shows as many lines as the text needs.
    size_t numberOfLines = 0;
    bool adjustsFontSizeToFitWidth = false;
    double minimumScaleFactor = 0;

    bool operator==(const ListContentTextProperties &) const = default;
};

// Sizing, tint, and symbol properties for the image in a list content view.
struct ListContentImageProperties {
    // Symbol images take the configuration; unset uses the body style at the large scale.
    std::optional<ImageSymbolConfiguration> preferredSymbolConfiguration;
    // Template images draw in it; unset uses the tint color.
    std::optional<Color> tintColor;
    double cornerRadius = 0;
    // A zero dimension leaves the image's own size.
    lightmorph::Size maximumSize;
    // The space the image occupies at least, so rows with different images align their text. With no width,
    // that of a symbol follows the text's size.
    lightmorph::Size reservedLayoutSize;
};

// Content description for a list cell, header, or footer: an image, primary text, and secondary
// text laid out by a ListContentView. The factory methods return standard styles with preset
// fonts, colors, and margins.
class ListContentConfiguration final : public ContentConfiguration {
    public:
    // This and the next two take the sidebar's metrics in a sidebar's list, but for what has been changed.
    static ListContentConfiguration cell();

    static ListContentConfiguration subtitleCell();

    // The secondary text trails the text on the same line when both fit.
    static ListContentConfiguration valueCell();

    static ListContentConfiguration sidebarCell();

    static ListContentConfiguration sidebarSubtitleCell();

    static ListContentConfiguration accompaniedSidebarCell();

    static ListContentConfiguration accompaniedSidebarSubtitleCell();

    static ListContentConfiguration header();

    static ListContentConfiguration footer();

    static ListContentConfiguration plainHeader();

    static ListContentConfiguration plainFooter();

    static ListContentConfiguration groupedHeader();

    static ListContentConfiguration groupedFooter();

    static ListContentConfiguration sidebarHeader();

    static ListContentConfiguration prominentInsetGroupedHeader();

    static ListContentConfiguration extraProminentInsetGroupedHeader();

    std::shared_ptr<const Image> image;
    std::optional<std::string> text;
    std::optional<AttributedString> attributedText;
    std::optional<std::string> secondaryText;
    std::optional<AttributedString> secondaryAttributedText;

    ListContentImageProperties imageProperties;
    ListContentTextProperties textProperties;
    ListContentTextProperties secondaryTextProperties;

    DirectionalEdgeInsets directionalLayoutMargins;
    // Axes on which the view's margins are at least its superview's (the cell's).
    Axis axesPreservingSuperviewLayoutMargins = Axis::Horizontal;
    double imageToTextPadding = 16;
    double textToSecondaryTextVerticalPadding = 4;
    double textToSecondaryTextHorizontalPadding = 8;
    bool prefersSideBySideTextAndSecondaryText = false;
    // The width of a column at whose end the text is, on one line, with the secondary text after it.
    std::optional<double> textColumnWidth;
    // Everything in white, on a strong color. `updated` sets it.
    bool isEmphasized = false;

    // Whether the content enforces a minimum list-row height (enabled for cell styles).
    bool enforcesMinimumHeight() const {
        return minimumHeightStyle_ != MinimumHeight::None;
    }

    // The minimum height for the traits: the default list row height.
    double minimumHeight(const TraitCollection &traits) const;

    // The room that a symbol gets beside 17 point text.
    double standardImageWidth() const;

    std::shared_ptr<View> makeContentView() const override;

    std::shared_ptr<const ContentConfiguration> updated(const CellConfigurationState &state) const override;

    private:
    enum class MinimumHeight { None, Row, SidebarRow };

    // Those that a sidebar or a television changes.
    enum class Style { Other, Cell, Subtitle, Value, SidebarCell, Header, Footer };

    void adaptToSidebar();

    void adaptToTelevision();

    // Takes what still is as in the first one from the second.
    void replaceDefaults(const ListContentConfiguration &from, const ListContentConfiguration &to);

    MinimumHeight minimumHeightStyle_ = MinimumHeight::None;
    Style style_ = Style::Other;
};
} // namespace morphglass
