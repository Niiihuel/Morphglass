//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Views/CollectionView/CollectionView.h"
#include "Morphglass/Views/View/EdgeInsets.h"
#include <limits>
#include <memory>
#include <optional>

namespace morphglass {

namespace detail::flowLayout {
class FlowLayoutInfo;
class FlowLayoutSection;
} // namespace detail::flowLayout

// Reference region from which section insets are measured.
enum class CollectionViewFlowLayoutSectionInsetReference {
    FromContentInset,
    FromSafeArea,
    FromLayoutMargins
};

// Sentinel value for estimatedItemSize that sizes every item from its cell and estimates unmeasured
// items using the mean of measured sizes.
inline constexpr lightmorph::Size CollectionViewFlowLayoutAutomaticSize{
    std::numeric_limits<double>::max(), std::numeric_limits<double>::max()
};

// Delegate supplying per-item and per-section flow layout metrics. Returning std::nullopt falls
// back to the layout's property. The layout queries sizeForItemAtIndexPath for the first item of
// a pass; if that returns std::nullopt, it treats the method as unimplemented for the entire pass.
class CollectionViewDelegateFlowLayout : public CollectionViewDelegate {
    public:
    virtual std::optional<lightmorph::Size>
    sizeForItemAtIndexPath(CollectionView &, CollectionViewLayout &, const IndexPath &) {
        return std::nullopt;
    }

    virtual std::optional<EdgeInsets>
    insetForSectionAtIndex(CollectionView &, CollectionViewLayout &, size_t) {
        return std::nullopt;
    }

    virtual std::optional<double>
    minimumLineSpacingForSectionAtIndex(CollectionView &, CollectionViewLayout &, size_t) {
        return std::nullopt;
    }

    virtual std::optional<double>
    minimumInteritemSpacingForSectionAtIndex(CollectionView &, CollectionViewLayout &, size_t) {
        return std::nullopt;
    }

    virtual std::optional<lightmorph::Size>
    referenceSizeForHeaderInSection(CollectionView &, CollectionViewLayout &, size_t) {
        return std::nullopt;
    }

    virtual std::optional<lightmorph::Size>
    referenceSizeForFooterInSection(CollectionView &, CollectionViewLayout &, size_t) {
        return std::nullopt;
    }
};

// Invalidation context for flow layouts. Both flags default to true: a plain invalidation asks
// the delegate for its metrics again and recomputes every frame.
class CollectionViewFlowLayoutInvalidationContext : public CollectionViewLayoutInvalidationContext {
    public:
    bool invalidateFlowLayoutDelegateMetrics() const {
        return invalidateFlowLayoutDelegateMetrics_;
    }

    void setInvalidateFlowLayoutDelegateMetrics(bool invalidate) {
        invalidateFlowLayoutDelegateMetrics_ = invalidate;
    }

    bool invalidateFlowLayoutAttributes() const {
        return invalidateFlowLayoutAttributes_;
    }

    void setInvalidateFlowLayoutAttributes(bool invalidate) {
        invalidateFlowLayoutAttributes_ = invalidate;
    }

    private:
    bool invalidateFlowLayoutDelegateMetrics_ = true;
    bool invalidateFlowLayoutAttributes_ = true;
};

// Lays items out in lines that wrap across the scroll direction, with optional section headers and
// footers.
//
// Lines are justified edge to edge, and the last, incomplete line is left aligned; items are
// centered across each line. Headers and footers span the collection view across the scroll
// direction and sit above cells (zIndex 10). With estimatedItemSize set, cells size themselves with
// sizeThatFits (see CollectionView.md).
class CollectionViewFlowLayout : public CollectionViewLayout {
    public:
    CollectionViewFlowLayout();

    ~CollectionViewFlowLayout() override;

    CollectionViewScrollDirection scrollDirection() const {
        return scrollDirection_;
    }

    void setScrollDirection(CollectionViewScrollDirection direction);

    double minimumLineSpacing() const {
        return lineSpacing_;
    }

    void setMinimumLineSpacing(double spacing);

    double minimumInteritemSpacing() const {
        return interitemSpacing_;
    }

    void setMinimumInteritemSpacing(double spacing);

    lightmorph::Size itemSize() const {
        return itemSize_;
    }

    void setItemSize(lightmorph::Size size);

    lightmorph::Size estimatedItemSize() const {
        return estimatedItemSize_;
    }

    void setEstimatedItemSize(lightmorph::Size size);

    EdgeInsets sectionInset() const {
        return sectionInset_;
    }

    void setSectionInset(EdgeInsets inset);

    CollectionViewFlowLayoutSectionInsetReference sectionInsetReference() const {
        return sectionInsetReference_;
    }

    void setSectionInsetReference(CollectionViewFlowLayoutSectionInsetReference reference) {
        sectionInsetReference_ = reference;
    }

    // Only the extent along the scroll direction is used; headers and footers span the other axis.
    lightmorph::Size headerReferenceSize() const {
        return headerReferenceSize_;
    }

    void setHeaderReferenceSize(lightmorph::Size size);

    lightmorph::Size footerReferenceSize() const {
        return footerReferenceSize_;
    }

    void setFooterReferenceSize(lightmorph::Size size);

    bool sectionHeadersPinToVisibleBounds() const {
        return sectionHeadersPinToVisibleBounds_;
    }

    void setSectionHeadersPinToVisibleBounds(bool pins) {
        sectionHeadersPinToVisibleBounds_ = pins;
    }

    bool sectionFootersPinToVisibleBounds() const {
        return sectionFootersPinToVisibleBounds_;
    }

    void setSectionFootersPinToVisibleBounds(bool pins) {
        sectionFootersPinToVisibleBounds_ = pins;
    }

    // MARK: CollectionViewLayout

    std::shared_ptr<CollectionViewLayoutInvalidationContext> makeInvalidationContext() const override;

    void invalidateLayoutWithContext(
        const std::shared_ptr<CollectionViewLayoutInvalidationContext> &context
    ) override;

    void prepareLayout() override;

    lightmorph::Size collectionViewContentSize() override;

    std::vector<std::shared_ptr<CollectionViewLayoutAttributes>>
    layoutAttributesForElementsInRect(lightmorph::Rect rect) override;

    std::shared_ptr<CollectionViewLayoutAttributes>
    layoutAttributesForItemAtIndexPath(const IndexPath &indexPath) override;

    std::shared_ptr<CollectionViewLayoutAttributes> layoutAttributesForSupplementaryViewOfKind(
        const std::string &elementKind, const IndexPath &indexPath
    ) override;

    bool shouldInvalidateLayoutForBoundsChange(lightmorph::Rect newBounds) override;

    std::shared_ptr<CollectionViewLayoutInvalidationContext>
    invalidationContextForBoundsChange(lightmorph::Rect newBounds) override;

    bool shouldInvalidateLayoutForPreferredLayoutAttributes(
        const std::shared_ptr<CollectionViewLayoutAttributes> &preferredAttributes,
        const std::shared_ptr<CollectionViewLayoutAttributes> &originalAttributes
    ) override;

    std::shared_ptr<CollectionViewLayoutInvalidationContext> invalidationContextForPreferredLayoutAttributes(
        const std::shared_ptr<CollectionViewLayoutAttributes> &preferredAttributes,
        const std::shared_ptr<CollectionViewLayoutAttributes> &originalAttributes
    ) override;

    CollectionViewLayoutAxis layoutAxis() const override;

    bool estimatesSizes() const override;

    bool constrainsWidthForSelfSizing(const CollectionViewLayoutAttributes &) const override {
        return false;
    }

    bool constrainsHeightForSelfSizing(const CollectionViewLayoutAttributes &) const override {
        return false;
    }

    private:
    // Recomputes flow layout sections and item frames for the current viewport.
    void fetchItemsInfo();

    // Collects item, header, and footer sizing metrics from the delegate and layout properties.
    void getSizingInfos();

    // Arranges items into rows/columns and updates section positions for the current layout.
    void updateItemsLayout();

    double dimension() const;

    bool boundsAndInsetsAreValidForReferenceDimension() const;

    EdgeInsets adjustedSectionInset(EdgeInsets inset, bool horizontalAxis) const;

    lightmorph::Size effectiveEstimatedItemSize() const;

    std::optional<lightmorph::Rect> frameForItem(const IndexPath &indexPath) const;

    std::optional<lightmorph::Rect> frameForHeaderInSection(size_t section, lightmorph::Rect visible) const;

    std::optional<lightmorph::Rect> frameForFooterInSection(size_t section, lightmorph::Rect visible) const;

    lightmorph::Rect visibleRect() const;

    void invalidateAfterSetterChange();

    void resetCachedItems();

    CollectionViewScrollDirection scrollDirection_ = CollectionViewScrollDirection::Vertical;
    double interitemSpacing_ = 10;
    double lineSpacing_ = 10;
    lightmorph::Size itemSize_{50, 50};
    lightmorph::Size estimatedItemSize_;
    lightmorph::Size headerReferenceSize_;
    lightmorph::Size footerReferenceSize_;
    EdgeInsets sectionInset_;
    CollectionViewFlowLayoutSectionInsetReference sectionInsetReference_ =
        CollectionViewFlowLayoutSectionInsetReference::FromContentInset;
    bool sectionHeadersPinToVisibleBounds_ = false;
    bool sectionFootersPinToVisibleBounds_ = false;
    bool layoutComputed_ = false;
    bool metricsValid_ = false;
    std::unique_ptr<detail::flowLayout::FlowLayoutInfo> data_;
    lightmorph::Size currentLayoutSize_;
    std::map<IndexPath, std::shared_ptr<CollectionViewLayoutAttributes>> cachedItemAttributes_;
    // Sizes measured by self-sizing cells, kept across invalidations.
    std::map<IndexPath, lightmorph::Size> measuredSizes_;
    lightmorph::Size measuredSum_;
    size_t measuredCount_ = 0;
};

} // namespace morphglass
