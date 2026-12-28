//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/Control/Control.h"
#include <memory>
#include <string>

namespace morphglass {
class ImageView;
class Label;

// A picture to choose, with a title and a subtitle below it. On a television the picture comes closer with
// the focus, and what is below makes room for it.
class PosterView : public Control {
    public:
    static std::shared_ptr<PosterView>
    create(std::shared_ptr<const Image> image, std::string title = {}, std::string subtitle = {});

    void setImage(std::shared_ptr<const Image> image);

    void setTitle(std::string title);

    void setSubtitle(std::string subtitle);

    // Over the picture, and cut by its corners, such as a badge or the progress.
    const std::shared_ptr<View> &contentView() const {
        return content_;
    }

    // How many times as high as it is wide the picture is; without one, as its image.
    void setAspectRatio(std::optional<double> ratio);

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    std::optional<FocusEffect> focusEffect() const override;

    protected:
    void layoutSubviews() override;

    void stateDidChange() override;

    void focusDidChange(bool focused) override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    std::string defaultAccessibilityLabel() const override;

    AccessibilityTraits accessibilityRole() const override {
        return AccessibilityTraits::Button;
    }

    private:
    void install();

    void updateFonts();

    void updateColors();

    lightmorph::Rect pictureFrame(double width) const;

    // What comes closer, whose shadow is out of the picture's corners.
    std::shared_ptr<View> picture_;
    std::shared_ptr<View> clip_;
    std::shared_ptr<ImageView> image_;
    std::shared_ptr<View> content_;
    std::shared_ptr<Label> title_;
    std::shared_ptr<Label> subtitle_;
    std::string titleText_;
    std::string subtitleText_;
    std::optional<double> ratio_;
};

// A surface to choose, with any content. On a television it comes closer with the focus over a white plate,
// where its content takes the light appearance.
class CardView : public Control {
    public:
    static std::shared_ptr<CardView> create(std::shared_ptr<View> content = nullptr);

    // Fills the card, whose corners cut it.
    const std::shared_ptr<View> &contentView() const {
        return content_;
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    std::optional<FocusEffect> focusEffect() const override;

    protected:
    void layoutSubviews() override;

    void stateDidChange() override;

    void focusDidChange(bool focused) override;

    AccessibilityTraits accessibilityRole() const override {
        return AccessibilityTraits::Button;
    }

    private:
    std::shared_ptr<View> surface_;
    std::shared_ptr<View> content_;
};
} // namespace morphglass
