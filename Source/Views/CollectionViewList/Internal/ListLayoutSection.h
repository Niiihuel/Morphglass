//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Views/CollectionViewCompositionalLayout/CollectionLayoutSection.h"

namespace morphglass::detail::list {
// The element kind of a list section's background color decoration.
inline const std::string backgroundElementKind = "CollectionViewListLayoutSectionBackgroundColorElementKind";

// One full-width row per item with an estimated height, the appearance's insets, headers and footers, and,
// on each element's attributes, the list's corners, margins and separators.
class ListLayoutSection final : public CollectionLayoutSection {
    public:
    // A table view's rows and headers have measurements of their own.
    static std::shared_ptr<ListLayoutSection> make(
        const CollectionLayoutListConfiguration &configuration,
        const CollectionLayoutEnvironment &environment,
        bool table = false,
        std::optional<double> rowHeight = std::nullopt
    );

    const CollectionLayoutListConfiguration &configuration() const {
        return configuration_;
    }

    void enrichLayoutAttributes(
        CollectionViewLayoutAttributes &attributes,
        size_t itemCount,
        const CollectionLayoutInteractionState &state
    ) const override;

    // The first section's top spacing depends on the collapse request.
    bool shouldInvalidateForScrollViewLayoutAdjustmentsChange() const override {
        return true;
    }

    private:
    void configureSeparator(
        CollectionViewLayoutAttributes &attributes,
        bool bottom,
        size_t itemCount,
        const CollectionLayoutInteractionState &state
    ) const;

    // Whether the item at the index path is the first-item header of the section.
    bool isHeaderItem(size_t item) const;

    ListLayoutSection(
        std::shared_ptr<CollectionLayoutGroup> group, const CollectionLayoutListConfiguration &configuration
    )
        : CollectionLayoutSection(std::move(group)), configuration_(configuration) {}

    CollectionLayoutListConfiguration configuration_;
    Color backgroundColor_;
    DirectionalEdgeInsets cellMargins_;
    // Those of headers, footers and the end of separators, which a table's cells exceed.
    DirectionalEdgeInsets boundaryMargins_;
    bool table_ = false;
    double cornerRadius_ = 0;
};

// The background of a list of the appearance: systemBackground for plain lists,
// systemGroupedBackground for grouped ones and secondarySystemBackground for sidebars.
Color defaultBackgroundColor(CollectionLayoutListAppearance appearance);

// The estimated row height of an appearance: the body font's line spacing, capped at the XXXL category,
// plus 30 pt (or twice the line spacing in sidebars).
// The least margin of a table's accessories and separators, and of the text of a list's cards.
inline constexpr double tableMargin = 20;

double defaultRowHeight(CollectionLayoutListAppearance appearance, const TraitCollection &traits);
} // namespace morphglass::detail::list
