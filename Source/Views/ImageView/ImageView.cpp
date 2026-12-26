//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Views/ImageView/ImageView.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Source/Views/ImageView/Internal/ImageContentLayout.h"
#include "Source/Views/ImageView/Internal/SymbolEffectPlayer.h"
#include <algorithm>
#include <cmath>

namespace morphglass {
ImageView::ImageView(std::shared_ptr<const Image> image) {
    setUserInteractionEnabled(false);
    setImage(std::move(image));
}

ImageView::~ImageView() = default;

const std::shared_ptr<const Image> &ImageView::image() const {
    return image_;
}

void ImageView::setImage(std::shared_ptr<const Image> image) {
    if (image_ == image) {
        return;
    }
    image_ = std::move(image);
    updateState();
    setNeedsLayout();
    invalidateIntrinsicContentSize();
}

void ImageView::addSymbolEffect(
    const SymbolEffect &effect,
    const SymbolEffectOptions &options,
    bool animated,
    std::function<void(bool finished)> completion
) {
    // Effects belong to symbols.
    if (!image_ || !image_->isSymbolImage()) {
        if (completion) {
            completion(false);
        }
        return;
    }
    if (!effects_) {
        effects_ = std::make_unique<detail::SymbolEffectPlayer>();
    }
    effects_->add(effect, options, animated && window(), std::move(completion));
    updateState();
    setNeedsAnimationUpdate();
}

void ImageView::removeSymbolEffect(SymbolEffect::Kind kind, bool animated) {
    if (effects_) {
        effects_->remove(kind, animated && window());
        setNeedsAnimationUpdate();
    }
}

void ImageView::removeAllSymbolEffects(bool animated) {
    if (effects_) {
        effects_->removeAll(animated && window());
        setNeedsAnimationUpdate();
    }
}

void ImageView::setSymbolImage(
    std::shared_ptr<const Image> image,
    SymbolReplaceTransition transition,
    const SymbolEffectOptions &options,
    std::function<void(bool finished)> completion
) {
    if (image == image_ || !image_ || !window()) {
        setImage(std::move(image));
        if (completion) {
            completion(true);
        }
        return;
    }
    if (!effects_) {
        effects_ = std::make_unique<detail::SymbolEffectPlayer>();
        // The image that leaves needs a layer of its own.
        setImageViewContents(currentImage());
    }
    effects_->replace(transition, options, std::move(completion));
    setImage(std::move(image));
    setNeedsAnimationUpdate();
}

bool ImageView::advanceAnimations(double timestamp) {
    bool goesOn = View::advanceAnimations(timestamp);
    if (tintTransition_) {
        auto &transition = *tintTransition_;
        if (!transition.start) {
            transition.start = timestamp;
        }
        transition.progress = std::clamp(transition.curve(timestamp - *transition.start), 0.0, 1.0);
        if (transition.progress == 1) {
            tintTransition_.reset();
        } else {
            goesOn = true;
        }
        updateState();
    }
    if (!effects_) {
        return goesOn;
    }
    if (effects_->advance(timestamp)) {
        return true;
    }
    // Its completions may have taken the player away or given it more to do.
    if (effects_ && effects_->isIdle()) {
        effects_->removeLayers();
        effects_.reset();
        updateState();
    }
    return goesOn;
}

lightmorph::Size ImageView::sizeThatFits(lightmorph::Size) const {
    return image_ ? image_->size() : lightmorph::Size{};
}

void ImageView::setContentGravity(lightmorph::ContentGravity gravity) {
    if (layer()->setContentGravity(gravity)) {
        updateState();
    }
}

// Template and symbol images are drawn again in the new tint. Template images (Image::rendersAsTemplate)
// draw in View::tintColor; dynamic tint colors, including an image's own, resolve with the view's traits.
void ImageView::tintColorDidChange() {
    View::tintColorDidChange();
    if (image_ && (image_->rendersAsTemplate() || image_->isSymbolImage())) {
        // Within an animation the tint goes from the one shown to the new one.
        if (auto curve = detail::ViewAnimationState::currentAnimationCurve(); curve && window()) {
            tintTransition_ = std::make_unique<TintTransition>(shownTint_, std::move(curve));
            setNeedsAnimationUpdate();
        } else {
            tintTransition_.reset();
        }
        updateState();
    }
}

void ImageView::setBounds(lightmorph::Rect bounds) {
    setViewGeometry(bounds, ViewGeometryMetric::Bounds);
}

void ImageView::setFrame(lightmorph::Rect frame) {
    setViewGeometry(frame, ViewGeometryMetric::Frame);
}

void ImageView::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    if (image_ && (previous.hasDifferentColorAppearance(traitCollection()) ||
                   previous.displayScale != traitCollection().displayScale)) {
        updateState();
    }
}

// A size change updates the state, which lays the image out again for the new size.
void ImageView::setViewGeometry(lightmorph::Rect rect, ViewGeometryMetric metric) {
    const auto previous = bounds().size;
    if (metric == ViewGeometryMetric::Frame) {
        View::setFrame(rect);
    } else {
        View::setBounds(rect);
    }
    const auto size = bounds().size;
    if (size.width != previous.width || size.height != previous.height) {
        updateState();
    }
}

void ImageView::updateState() {
    invalidateImageLayouts();
    setContentEffects(effectiveContentEffects(image_));
    // Under content effects a template draws in the effect's white tint.
    shownTint_ = contentEffectTintColor().value_or(tintColor()).resolvedColor(traitCollection());
    if (tintTransition_) {
        const auto from = tintTransition_->from.components(traitCollection());
        const auto to = shownTint_.components(traitCollection());
        const auto mix = [progress = static_cast<float>(tintTransition_->progress)](float a, float b) {
            return std::lerp(a, b, progress);
        };
        shownTint_ = Color(
            mix(from.red, to.red),
            mix(from.green, to.green),
            mix(from.blue, to.blue),
            mix(from.alpha, to.alpha)
        );
    }
    setImageViewContents(currentImage());
}

bool ImageView::imageSupportsMaterials(const std::shared_ptr<const Image> &image) const {
    return image && image->rendersAsTemplate();
}

std::vector<VibrancyEffect>
ImageView::effectiveContentEffects(const std::shared_ptr<const Image> &image) const {
    if (shouldRenderWithMonochromatic() && imageSupportsMaterials(image)) {
        const bool dimmed = tintAdjustmentMode() == TintAdjustmentMode::Dimmed;
        if (const auto effect = monochromaticContentEffect(dimmed ? dimmedTintAlpha : 1)) {
            return {*effect};
        }
        return {};
    }
    if (traitCollection().userInterfaceRenderingMode == UserInterfaceRenderingMode::Materials &&
        shouldAdaptToMaterials() && imageSupportsMaterials(image)) {
        if (const auto material = tintColor().resolvedMaterial(traitCollection())) {
            return {*material};
        }
    }
    return {};
}

bool ImageView::autoApplyMonochromaticVCM() const {
    return false;
}

// Updates the state when the current image supports materials.
void ImageView::monochromaticTreatmentStateDidChange() {
    if (imageSupportsMaterials(image_)) {
        updateState();
    }
}

void ImageView::invalidateImageLayouts() {
    layoutImage_.reset();
    layout_.reset();
}

// The image the view displays: a template image in the tint color, resolved for the view's traits.
// Template images are tinted directly into their rendered pixels, producing premultiplied tinted colors.
std::shared_ptr<const Image> ImageView::currentImage() const {
    auto displayed = image_ && image_->rendersAsTemplate() ? image_->withTintColor(shownTint_) : image_;
    return displayed ? displayed->withTraitCollection(traitCollection()) : nullptr;
}

void ImageView::setImageViewContents(const std::shared_ptr<const Image> &image) {
    const auto gravity = layer()->contentGravity();
    // Content modes from Center on place the image at its own size and need no bounds.
    const bool positional = gravity != lightmorph::ContentGravity::Resize &&
                            gravity != lightmorph::ContentGravity::ResizeAspect &&
                            gravity != lightmorph::ContentGravity::ResizeAspectFill;
    const auto imageSize = image ? image->size() : lightmorph::Size{};
    const auto size = bounds().size;
    const bool hasImage = imageSize.width > 0 && imageSize.height > 0;
    const bool hasBounds = size.width > 0 && size.height > 0;
    if (!hasImage || (!positional && !hasBounds)) {
        layer()->setContent(nullptr);
        return;
    }
    if (effects_) {
        layer()->setContent(nullptr);
        effects_->show(*layer(), image, [&](const std::shared_ptr<const Image> &part) {
            return detail::ImageContentLayout::layoutForSource(
                part, layer()->contentGravity(), preferredContentScaleFactor(), size
            );
        });
        return;
    }
    const auto &layout = layoutForImage(image, size);
    if (layout.hasContents()) {
        applyImageLayout(layout);
    } else {
        layer()->setContent(nullptr);
    }
}

const detail::ImageContentLayout &
ImageView::layoutForImage(const std::shared_ptr<const Image> &image, lightmorph::Size size) {
    if (!layout_ || layoutImage_ != image) {
        layout_ = std::make_unique<detail::ImageContentLayout>(detail::ImageContentLayout::layoutForSource(
            image, layer()->contentGravity(), preferredContentScaleFactor(), size
        ));
        layoutImage_ = image;
    }
    return *layout_;
}

void ImageView::applyImageLayout(const detail::ImageContentLayout &layout) {
    layout.applyTo(*layer());
    // Enable edge antialiasing on the backing layer when displaying a symbol image.
    const auto image = currentImage();
    setLayerAllowsEdgeAntialiasing(image && image->isSymbolImage());
}

void ImageView::setLayerAllowsEdgeAntialiasing(bool allows) {
    if (layer()->allowsEdgeAntialiasing() != layerAllowsEdgeAntialiasing_) {
        edgeAntialiasingSetExternally_ = true;
    }
    layerAllowsEdgeAntialiasing_ = allows;
    if (!edgeAntialiasingSetExternally_) {
        layer()->setAllowsEdgeAntialiasing(allows);
    }
}

// The trait collection's display scale. With the display scale unspecified the layout uses the image's own
// scale.
double ImageView::preferredContentScaleFactor() const {
    return traitCollection().displayScale;
}
} // namespace morphglass
