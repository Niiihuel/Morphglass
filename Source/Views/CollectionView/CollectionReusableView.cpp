//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Views/CollectionView/CollectionReusableView.h"
#include "Morphglass/Views/CollectionView/CollectionView.h"
#include "Morphglass/Views/CollectionViewList/ListLayoutAttributes.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace morphglass {

CollectionReusableView::CollectionReusableView() {
    layer()->setName("CollectionReusableView");
}

CollectionReusableView::~CollectionReusableView() = default;

void CollectionReusableView::prepareForReuse() {}

void CollectionReusableView::applyLayoutAttributes(const CollectionViewLayoutAttributes &) {}

void CollectionReusableView::willTransitionFromLayout(
    const std::shared_ptr<CollectionViewLayout> &, const std::shared_ptr<CollectionViewLayout> &
) {}

void CollectionReusableView::didTransitionFromLayout(
    const std::shared_ptr<CollectionViewLayout> &, const std::shared_ptr<CollectionViewLayout> &
) {}

std::shared_ptr<CollectionViewLayoutAttributes>
CollectionReusableView::preferredLayoutAttributesFittingAttributes(
    const std::shared_ptr<CollectionViewLayoutAttributes> &attributes
) {
    if (constrainsWidth_ && constrainsHeight_) {
        return attributes;
    }
    const auto proposed = attributes->size();
    constexpr double unbounded = std::numeric_limits<double>::infinity();
    const auto fitting = sizeThatFits({
        constrainsWidth_ ? proposed.width : unbounded,
        constrainsHeight_ ? proposed.height : unbounded,
    });
    const lightmorph::Size size{
        constrainsWidth_ || !std::isfinite(fitting.width) ? proposed.width : fitting.width,
        constrainsHeight_ || !std::isfinite(fitting.height) ? proposed.height : fitting.height,
    };
    if (size == proposed) {
        return attributes;
    }
    auto preferred = attributes->copy();
    preferred->setSize(size);
    return preferred;
}

void CollectionReusableView::setLayoutAttributes(
    const std::shared_ptr<CollectionViewLayoutAttributes> &attributes, bool force
) {
    if (!attributes) {
        return;
    }
    if (!force && layoutAttributes_ && layoutAttributes_->isEqual(*attributes) &&
        std::abs(attributes->alpha() * dragAlpha_ - alpha()) <= 0.0001) {
        return;
    }
    layoutAttributes_ = attributes->copy();
    const auto size = attributes->size();
    setCenter(attributes->center());
    setBounds({0, 0, size.width, size.height});
    setAlpha(attributes->alpha() * dragAlpha_);
    setTransform(attributes->transform3D());
    auto applied = layoutAttributes_;
    if (joinsRowsBelow_) {
        applied = applied->copy();
        applied->setMaskedCorners(applied->maskedCorners() & CornerMask::Top);
        if (applied->listAttributes()) {
            const auto list = std::make_shared<ListLayoutAttributes>(*applied->listAttributes());
            list->maskedCorners = list->maskedCorners & CornerMask::Top;
            applied->setListAttributes(list);
        }
    }
    updateMaskingUsingAttributes(applied.get());
    applyLayoutAttributes(*applied);
}

void CollectionReusableView::setJoinsRowsBelow(bool joins) {
    joinsRowsBelow_ = joins;
    setLayoutAttributes(layoutAttributes_, true);
}

bool CollectionReusableView::appliesLayoutAttributesMaskingToReusableView() const {
    return true;
}

void CollectionReusableView::updateMaskingUsingAttributes(const CollectionViewLayoutAttributes *attributes) {
    const bool applies = appliesLayoutAttributesMaskingToReusableView();
    if (attributes && applies && attributes->masksToBounds()) {
        appliedMasksToBounds_ = true;
        setClipsToBounds(true);
    } else if (appliedMasksToBounds_) {
        setClipsToBounds(false);
        appliedMasksToBounds_ = false;
    }
    const CornerMask corners = attributes ? attributes->maskedCorners() : CornerMask::None;
    if (attributes && applies && attributes->cornerRadius() != 0) {
        appliedCornerRadius_ = true;
        // The corner provider resolves each corner of the configuration to at most half the view's shorter
        // side, so a 44-point single-row inset grouped cell takes 22, not the section's 26. The backing
        // layer renders the clamped radius directly.
        const lightmorph::Size size = bounds().size;
        const double radius = std::min(attributes->cornerRadius(), std::min(size.width, size.height) * 0.5);
        const auto cornerRadius = [&](CornerMask corner) { return contains(corners, corner) ? radius : 0.0; };
        layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        layer()->setCornerRadii({
            cornerRadius(CornerMask::MinXMinY),
            cornerRadius(CornerMask::MinXMaxY),
            cornerRadius(CornerMask::MaxXMaxY),
            cornerRadius(CornerMask::MaxXMinY),
        });
    } else if (appliedCornerRadius_) {
        layer()->setCornerRadii({});
        appliedCornerRadius_ = false;
    }
}

void CollectionReusableView::subviewIntrinsicContentSizeDidChange(View &) {
    if (const auto owner = collectionView()) {
        owner->contentSizeDidChange(*this);
    }
}

void CollectionReusableView::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    const auto owner = collectionView();
    if (owner && previous.layoutDirection != traitCollection().layoutDirection) {
        View::performWithoutAnimation([&] { owner->updateFlipsHorizontalAxisForView(*this); });
    }
}

} // namespace morphglass
