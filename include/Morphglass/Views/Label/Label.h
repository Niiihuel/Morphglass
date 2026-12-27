//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Text/ContentTransition.h"
#include "Morphglass/Text/StringLayout/StringLayout.h"
#include "Morphglass/Views/View/View.h"
#include <optional>
#include <vector>
#include <string>

namespace morphglass {
namespace detail {
class TextTransition;
}

// A view that displays read-only text. The label lays its text out with StringLayout and draws it
// into its layer at the display scale, redrawing whenever its text, attributes, size, or traits
// change. Text is centered vertically within the bounds.
class Label : public View {
    public:
    Label();

    ~Label() override;

    const std::string &text() const {
        return text_;
    }

    // Replaces the attributed text with plain text in the label's font and color.
    void setText(std::string text);

    const std::optional<AttributedString> &attributedText() const {
        return attributedText_;
    }

    // Runs that leave out their font, color or paragraph style take the label's.
    void setAttributedText(std::optional<AttributedString> text);

    const ContentTransition &contentTransition() const {
        return contentTransition_;
    }

    // How a text on one line gives way to another that is set inside View::animate. At once by default.
    void setContentTransition(ContentTransition transition) {
        contentTransition_ = transition;
    }

    const Font &font() const {
        return font_;
    }

    void setFont(Font font);

    const Color &textColor() const {
        return textColor_;
    }

    void setTextColor(Color color);

    TextAlignment textAlignment() const {
        return textAlignment_;
    }

    void setTextAlignment(TextAlignment alignment);

    void setSemanticContentAttribute(SemanticContentAttribute attribute) override;

    LineBreakMode lineBreakMode() const {
        return lineBreakMode_;
    }

    void setLineBreakMode(LineBreakMode mode);

    LineBreakStrategy lineBreakStrategy() const {
        return lineBreakStrategy_;
    }

    void setLineBreakStrategy(LineBreakStrategy strategy);

    // The most lines to show; zero shows as many as the bounds allow. One by default.
    size_t numberOfLines() const {
        return numberOfLines_;
    }

    void setNumberOfLines(size_t lines);

    bool isEnabled() const {
        return enabled_;
    }

    void setEnabled(bool enabled);

    bool isHighlighted() const {
        return highlighted_;
    }

    void setHighlighted(bool highlighted);

    const std::optional<Color> &highlightedTextColor() const {
        return highlightedTextColor_;
    }

    void setHighlightedTextColor(std::optional<Color> color);

    // Whether the font follows the preferred content size category: preferred and scaled fonts
    // are looked up again when the trait changes.
    bool adjustsFontForContentSizeCategory() const {
        return adjustsFontForContentSizeCategory_;
    }

    void setAdjustsFontForContentSizeCategory(bool adjusts);

    // Whether the font shrinks, down to the minimum scale factor, so the text fits the bounds.
    bool adjustsFontSizeToFitWidth() const {
        return adjustsFontSizeToFitWidth_;
    }

    void setAdjustsFontSizeToFitWidth(bool adjusts);

    double minimumScaleFactor() const {
        return minimumScaleFactor_;
    }

    void setMinimumScaleFactor(double factor);

    // The width multi-line text wraps at when sizeThatFits is given no width; zero uses the given
    // width.
    double preferredMaxLayoutWidth() const {
        return preferredMaxLayoutWidth_;
    }

    void setPreferredMaxLayoutWidth(double width);

    // The size of the text laid out in the given width (wrapping when more than one line is
    // allowed), rounded up to whole pixels. A single line reports its full width.
    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    // Unconstrained fitting size computed by calling sizeThatFits with unlimited bounds.
    lightmorph::Size intrinsicContentSize() const;

    // The rectangle the text occupies when laid out within `bounds` using `numberOfLines`, positioned
    // at the bounds' origin.
    virtual lightmorph::Rect textRectForBounds(lightmorph::Rect bounds, size_t numberOfLines) const;

    // Distance from the top of the bounds to the first or last line's baseline, rounded to the pixel,
    // measured for top-aligned text (excluding the vertical centering applied during drawing).
    double firstBaselineOffsetFromTop() const;

    double lastBaselineOffsetFromTop() const;

    // Marks the label to redraw its text on the next layout pass, for owners that temporarily replace
    // the label's layer contents (such as during a transition).
    void setNeedsDisplay();

    protected:
    bool isAccessibilityElementByDefault() const override {
        return !text_.empty();
    }

    std::string defaultAccessibilityLabel() const override {
        return text_;
    }

    AccessibilityTraits defaultAccessibilityTraits() const override {
        return AccessibilityTraits::StaticText;
    }

    void layoutSubviews() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    bool advanceAnimations(double timestamp) override;

    void animatableDataDidChange() override;

    void tintColorDidChange() override;

    void ancestorVisualEffectTintModeDidChange() override;

    void monochromaticTreatmentStateDidChange() override;

    MonochromaticTreatment supportedTreatmentForTreatment(MonochromaticTreatment treatment) const override;

    bool autoApplyMonochromaticVCM() const override;

    private:
    // Before the text changes: keeps the line that is drawn to move it to the next one.
    void beginContentTransition();

    void endContentTransition();

    // The part of the bounds the alignment holds the text to.
    double alignmentAnchor() const;

    AttributedString displayedString() const;

    AttributedString contentEffectString(const AttributedString &string) const;

    void resolveMaterialColor();

    void invalidateMonochromaticTreatment();

    bool materialTextColorFollowsTintColor() const;

    TextAttributes defaultAttributes() const;

    std::shared_ptr<const StringLayout>
    makeLayout(double width, double height, size_t lines, double fontScale) const;

    std::shared_ptr<const StringLayout>
    createLayout(double width, double height, size_t lines, double fontScale) const;

    std::shared_ptr<const StringLayout> fittedLayout(lightmorph::Size size, double &fontScale) const;

    void clearLayouts();
    // Whether the text takes one line in a width, where any wider place shows it the same.
    bool fitsInLine(double width) const;

    double pixelScale() const;

    std::string text_;
    std::optional<AttributedString> attributedText_;
    Font font_;
    Color textColor_ = Color::label();
    TextAlignment textAlignment_ = TextAlignment::Natural;
    LineBreakMode lineBreakMode_ = LineBreakMode::TruncatingTail;
    LineBreakStrategy lineBreakStrategy_ = LineBreakStrategy::Standard;
    size_t numberOfLines_ = 1;
    bool enabled_ = true;
    bool highlighted_ = false;
    std::optional<Color> highlightedTextColor_;
    bool adjustsFontForContentSizeCategory_ = false;
    bool adjustsFontSizeToFitWidth_ = false;
    double minimumScaleFactor_ = 0;
    double preferredMaxLayoutWidth_ = 0;
    bool needsDisplay_ = true;
    bool lastMaterialFollowsTint_ = false;
    std::shared_ptr<const StringLayout> drawnLayout_;
    ContentTransition contentTransition_;
    std::unique_ptr<detail::TextTransition> transition_;
    // Where the number that the transition animates was when it began.
    double transitionStart_ = 0;
    double transitionEnd_ = 0;

    // Recent layouts by their constraints: measurement, drawing and baselines ask for the same
    // few. Cleared whenever the text, its attributes or the traits change.
    struct CachedLayout {
        double width;
        double height;
        size_t lines;
        double fontScale;
        std::shared_ptr<const StringLayout> layout;
    };

    mutable std::vector<CachedLayout> layouts_;
    // The size of the whole text in one line; infinite when it takes several.
    mutable std::optional<lightmorph::Size> lineSize_;
    lightmorph::Size drawnSize_;
    double drawnScale_ = 0;
    double drawnOffset_ = 0;
};
} // namespace morphglass
