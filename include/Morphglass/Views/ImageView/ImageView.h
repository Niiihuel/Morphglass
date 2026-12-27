//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once
#include "Morphglass/Views/View/View.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Images/SymbolEffect.h"
#include <functional>
#include <memory>
#include <optional>

namespace morphglass {
namespace detail {
class ImageContentLayout;
class SymbolEffectPlayer;
} // namespace detail

class ImageView : public View {
    public:
    explicit ImageView(std::shared_ptr<const Image> image = nullptr);

    ~ImageView() override;

    const std::shared_ptr<const Image> &image() const;

    void setImage(std::shared_ptr<const Image> image);

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    // Uses Lightmorph's resize, aspect fit/fill, and positional content gravity. Symbol images are
    // re-rendered at the displayed size whenever resize, aspect fit, or aspect fill gravity is active.
    void setContentGravity(lightmorph::ContentGravity gravity);

    // Plays an effect on a symbol image, in place of the one of the same kind that was playing. The
    // completion tells whether it ended or another took its place.
    void addSymbolEffect(
        const SymbolEffect &effect,
        const SymbolEffectOptions &options = {},
        bool animated = true,
        std::function<void(bool finished)> completion = {}
    );

    // An effect that repeats ends the time it is playing.
    void removeSymbolEffect(SymbolEffect::Kind kind, bool animated = true);

    void removeAllSymbolEffects(bool animated = true);

    // Sets a symbol image that takes the place of the one before.
    void setSymbolImage(
        std::shared_ptr<const Image> image,
        SymbolReplaceTransition transition,
        const SymbolEffectOptions &options = {},
        std::function<void(bool finished)> completion = {}
    );

    void setBounds(lightmorph::Rect bounds) override;

    void setFrame(lightmorph::Rect frame) override;

    protected:
    AccessibilityTraits defaultAccessibilityTraits() const override {
        return AccessibilityTraits::Image;
    }

    void traitCollectionDidChange(const TraitCollection &previous) override;

    void tintColorDidChange() override;

    bool advanceAnimations(double timestamp) override;

    void monochromaticTreatmentStateDidChange() override;

    bool autoApplyMonochromaticVCM() const override;

    private:
    enum class ViewGeometryMetric { Frame, Bounds };

    // A change of the tint that goes along with an animation.
    struct TintTransition {
        Color from;
        std::function<double(double)> curve;
        std::optional<double> start;
        double progress = 0;
    };

    void setViewGeometry(lightmorph::Rect rect, ViewGeometryMetric metric);

    void updateState();

    bool imageSupportsMaterials(const std::shared_ptr<const Image> &image) const;

    std::vector<VibrancyEffect> effectiveContentEffects(const std::shared_ptr<const Image> &image) const;

    void invalidateImageLayouts();

    std::shared_ptr<const Image> currentImage() const;

    void setImageViewContents(const std::shared_ptr<const Image> &image);

    const detail::ImageContentLayout &
    layoutForImage(const std::shared_ptr<const Image> &image, lightmorph::Size size);

    void applyImageLayout(const detail::ImageContentLayout &layout);

    // Sets the layer's allowsEdgeAntialiasing unless someone else changed it since the image view last set
    // it.
    void setLayerAllowsEdgeAntialiasing(bool allows);

    double preferredContentScaleFactor() const;

    std::shared_ptr<const Image> image_;
    std::shared_ptr<const Image> layoutImage_;
    std::unique_ptr<detail::ImageContentLayout> layout_;
    std::unique_ptr<TintTransition> tintTransition_;
    // What a template image is drawn in.
    Color shownTint_;
    // While effects run, and after one that leaves the symbol changed.
    std::unique_ptr<detail::SymbolEffectPlayer> effects_;
    // the edge antialiasing the image view last gave its layer.
    bool layerAllowsEdgeAntialiasing_ = false;
    // the layer's edge antialiasing was changed by someone else.
    bool edgeAntialiasingSetExternally_ = false;
};
} // namespace morphglass
