//
//  Created by ktiays on 2026/11/13.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/View/View.h"
#include <memory>
#include <optional>

namespace morphglass {

enum class ProgressViewStyle : int {
    Default = 0,
    Bar = 1,
};

// Linear progress bar view with standard capsule geometry, dynamic colors, and in-process linear
// progress animation.
class ProgressView : public View {
    public:
    explicit ProgressView(ProgressViewStyle style = ProgressViewStyle::Default);

    ~ProgressView() override;

    ProgressViewStyle progressViewStyle() const;

    void setProgressViewStyle(ProgressViewStyle style);

    float progress() const;

    void setProgress(float progress);

    void setProgress(float progress, bool animated);

    const std::optional<Color> &progressTintColor() const;

    void setProgressTintColor(std::optional<Color> color);

    const std::optional<Color> &trackTintColor() const;

    void setTrackTintColor(std::optional<Color> color);

    const std::shared_ptr<const Image> &progressImage() const;

    // Clears progressTintColor.
    void setProgressImage(std::shared_ptr<const Image> image);

    const std::shared_ptr<const Image> &trackImage() const;

    void setTrackImage(std::shared_ptr<const Image> image);

    EdgeInsets alignmentRectInsets() const;

    std::optional<AccessibilityRange> accessibilityRange() const override;

    lightmorph::Size sizeThatFits(lightmorph::Size availableSize) const override;

    // Clamps height to sizeThatFits.
    void setBounds(lightmorph::Rect bounds) override;

    // Clamps height to sizeThatFits.
    void setFrame(lightmorph::Rect frame) override;

    void setSemanticContentAttribute(SemanticContentAttribute attribute) override;

    protected:
    bool isAccessibilityElementByDefault() const override {
        return true;
    }

    std::string defaultAccessibilityValue() const override;

    void layoutSubviews() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    void tintColorDidChange() override;

    bool advanceAnimations(double timestamp) override;

    private:
    struct ProgressAnimation {
        double fromProgress = 0.0;
        double toProgress = 0.0;
        double fromAlpha = 0.0;
        double toAlpha = 0.0;
        double duration = 0.0;
        std::optional<double> startTimestamp;
    };

    static lightmorph::Size defaultSize();

    void setProgressAnimated(float progress, double duration);

    Color defaultTrackColorForCurrentStyle() const;

    void updateImages();

    void applyCustomImage(
        const std::shared_ptr<lightmorph::Layer> &targetLayer,
        const std::shared_ptr<const Image> &image,
        lightmorph::Size size
    ) const;

    void layoutProgressLayers();

    void resizeHeightToFit();

    std::shared_ptr<lightmorph::Layer> trackLayer_;
    std::shared_ptr<lightmorph::Layer> progressLayer_;
    ProgressViewStyle progressViewStyle_ = ProgressViewStyle::Default;
    float progress_ = 0.0f;
    double displayedProgress_ = 0.0;
    double displayedAlpha_ = 0.0;
    std::optional<ProgressAnimation> progressAnimation_;
    bool isAnimating_ = false;
    std::optional<Color> progressTintColor_;
    std::optional<Color> trackTintColor_;
    std::shared_ptr<const Image> progressImage_;
    std::shared_ptr<const Image> trackImage_;
};

} // namespace morphglass
