//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Views/BackgroundConfiguration/BackgroundConfiguration.h"
#include "Source/Application/Internal/TelevisionMeasures.h"
#include "Source/Colors/Internal/ControlColors.h"

namespace morphglass {
BackgroundConfiguration BackgroundConfiguration::clear() {
    BackgroundConfiguration configuration(Style::Custom);
    configuration.backgroundColor = Color::clear();
    return configuration;
}

BackgroundConfiguration BackgroundConfiguration::listPlainCell() {
    return BackgroundConfiguration(Style::ListPlainCell).updated({});
}

BackgroundConfiguration BackgroundConfiguration::listPlainHeaderFooter() {
    return BackgroundConfiguration(Style::ListPlainHeaderFooter).updated({});
}

BackgroundConfiguration BackgroundConfiguration::listGroupedCell() {
    return BackgroundConfiguration(Style::ListGroupedCell).updated({});
}

BackgroundConfiguration BackgroundConfiguration::listGroupedHeaderFooter() {
    return BackgroundConfiguration(Style::ListGroupedHeaderFooter).updated({});
}

BackgroundConfiguration BackgroundConfiguration::listSidebarHeader() {
    return BackgroundConfiguration(Style::ListSidebarHeader).updated({});
}

BackgroundConfiguration BackgroundConfiguration::listSidebarCell() {
    return BackgroundConfiguration(Style::ListSidebarCell).updated({});
}

BackgroundConfiguration BackgroundConfiguration::listAccompaniedSidebarCell() {
    return BackgroundConfiguration(Style::ListAccompaniedSidebarCell).updated({});
}

BackgroundConfiguration BackgroundConfiguration::updated(const CellConfigurationState &state) const {
    // TableCell{Plain,Grouped}BackgroundColor, which are systemBackground and
    // secondarySystemGroupedBackground, and systemGray4 while highlighted or selected.
    auto result = *this;
    if (detail::isTelevision(state.traitCollection) && style_ != Style::Custom) {
        // The focus brings a plate of its own, and every row of a group is a capsule.
        const bool sidebar = style_ == Style::ListSidebarCell || style_ == Style::ListAccompaniedSidebarCell;
        const bool filled =
            !state.isFocused && (style_ == Style::ListGroupedCell || (sidebar && state.isSelected));
        result.backgroundColor = filled ? detail::television::fillColor() : Color::clear();
        result.cornerRadius = detail::television::rowCornerRadius;
        return result;
    }
    const bool emphasized =
        state.isHighlighted || state.isSelected || state.cellDropState == CellDropState::Targeted;
    const auto strong = state.isDesktopDropTarget() ? detail::selectedContentColor() : Color::systemGray4();
    switch (style_) {
        case Style::Custom:
            break;
        case Style::ListPlainCell:
            result.backgroundColor =
                state.isSwiped ? Color::systemGray5() : (emphasized ? strong : detail::surfaceColor());
            break;
        case Style::ListGroupedCell:
            result.backgroundColor = state.isSwiped
                                         ? Color::systemGray5()
                                         : (emphasized ? strong : Color::secondarySystemGroupedBackground());
            break;
        case Style::ListPlainHeaderFooter:
            // Where it stays at an edge, that edge's effect is behind it.
        case Style::ListGroupedHeaderFooter:
        case Style::ListSidebarHeader:
            result.backgroundColor = Color::clear();
            break;
        case Style::ListSidebarCell:
        case Style::ListAccompaniedSidebarCell:
            // A selected sidebar row fills with quaternarySystemFill in a 26-point rounded shape,
            // capped at half the row's height.
            result.backgroundColor = state.isDesktopDropTarget()         ? strong
                                     : state.isSelectedInTabletSidebar() ? Color::tintColor()
                                     : emphasized                        ? Color::quaternarySystemFill()
                                                                         : Color::clear();
            result.cornerRadius = 26;
            break;
    }
    return result;
}

Color BackgroundConfiguration::resolvedBackgroundColor(const Color &tintColor) const {
    const auto color = backgroundColor.value_or(tintColor);
    return backgroundColorTransformer ? backgroundColorTransformer(color) : color;
}
} // namespace morphglass
