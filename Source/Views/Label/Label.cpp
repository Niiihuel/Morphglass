//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Views/Label/Label.h"
#include "Source/Application/Internal/TelevisionMeasures.h"
#include "Source/Views/Label/Internal/TextTransition.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace morphglass {
namespace {
constexpr double unlimited = 1000000;

// Every font of the string scaled by a factor, as a label shrinks text to fit.
AttributedString scaledString(const AttributedString &string, const Font &font, double scale) {
    if (scale == 1) {
        return string;
    }
    AttributedString result;
    for (const auto &run : string.runs()) {
        auto attributes = run.attributes;
        const auto &runFont = attributes.font ? *attributes.font : font;
        attributes.font = runFont.withSize(runFont.pointSize() * scale);
        result.append(run.text, attributes);
    }
    return result;
}

bool fits(const StringLayout &layout) {
    return !layout.isTruncated() && !layout.isOverflowing();
}
} // namespace

Label::Label() {
    setUserInteractionEnabled(false);
}

Label::~Label() = default;

void Label::beginContentTransition() {
    using State = detail::ViewAnimationState;
    if (contentTransition_.kind == ContentTransition::Kind::Identity || !State::isCapturing() ||
        State::currentAnimationDuration() <= 0 || !window() || numberOfLines_ != 1 || !drawnLayout_) {
        endContentTransition();
        return;
    }
    if (!transition_) {
        transition_ = std::make_unique<detail::TextTransition>();
    }
    transition_->leave(
        {drawnLayout_, text_, drawnSize_, drawnOffset_, alignmentAnchor(), drawnScale_}, contentTransition_
    );
    // A number that only grows, so that a transition may begin before the last one ends.
    if (animatableData().empty()) {
        performWithoutAnimation([this] { setAnimatableData({0}); });
    }
    transitionStart_ = animatableData().front();
    transitionEnd_ = std::max(transitionEnd_, transitionStart_) + 1;
    setAnimatableData({transitionEnd_});
}

void Label::endContentTransition() {
    if (transition_) {
        transition_.reset();
        setNeedsDisplay();
    }
}

bool Label::advanceAnimations(double timestamp) {
    const bool goesOn = View::advanceAnimations(timestamp);
    if (!transition_) {
        return goesOn;
    }
    if (detail::ViewAnimationState::targetValue(*this, AnimatableProperty::Data)) {
        return true;
    }
    endContentTransition();
    return goesOn;
}

void Label::animatableDataDidChange() {
    if (transition_ && !transition_->isWaiting()) {
        transition_->update(
            (animatableData().front() - transitionStart_) / (transitionEnd_ - transitionStart_), bounds().size
        );
    }
}

double Label::alignmentAnchor() const {
    const auto alignment = defaultAttributes().paragraphStyle->alignment;
    return alignment == TextAlignment::Center ? 0.5 : alignment == TextAlignment::Right ? 1 : 0;
}

void Label::setText(std::string text) {
    if (text == text_ && !attributedText_) {
        return;
    }
    beginContentTransition();
    text_ = std::move(text);
    attributedText_.reset();
    setNeedsDisplay();
    invalidateMonochromaticTreatment();
    invalidateIntrinsicContentSize();
}

void Label::setAttributedText(std::optional<AttributedString> text) {
    if (text == attributedText_) {
        return;
    }
    beginContentTransition();
    text_ = text ? text->string() : std::string();
    attributedText_ = std::move(text);
    setNeedsDisplay();
    invalidateMonochromaticTreatment();
    invalidateIntrinsicContentSize();
}

void Label::setFont(Font font) {
    if (font == font_) {
        return;
    }
    // The styles of a television are its own, asked for or not.
    font_ = adjustsFontForContentSizeCategory_ || detail::isTelevision(traitCollection())
                ? font.fontAdjustedForContentSizeCategory(traitCollection())
                : std::move(font);
    setNeedsDisplay();
    invalidateIntrinsicContentSize();
}

void Label::setTextColor(Color color) {
    if (color == textColor_) {
        return;
    }
    textColor_ = std::move(color);
    setNeedsDisplay();
    resolveMaterialColor();
}

void Label::setTextAlignment(TextAlignment alignment) {
    if (alignment == textAlignment_) {
        return;
    }
    textAlignment_ = alignment;
    setNeedsDisplay();
}

void Label::setSemanticContentAttribute(SemanticContentAttribute attribute) {
    const bool changes = attribute != semanticContentAttribute();
    View::setSemanticContentAttribute(attribute);
    if (changes) {
        setNeedsDisplay();
    }
}

void Label::setLineBreakMode(LineBreakMode mode) {
    if (mode == lineBreakMode_) {
        return;
    }
    lineBreakMode_ = mode;
    setNeedsDisplay();
}

void Label::setLineBreakStrategy(LineBreakStrategy strategy) {
    if (strategy != lineBreakStrategy_) {
        lineBreakStrategy_ = strategy;
        setNeedsDisplay();
    }
}

void Label::setNumberOfLines(size_t lines) {
    if (lines == numberOfLines_) {
        return;
    }
    numberOfLines_ = lines;
    setNeedsDisplay();
    invalidateIntrinsicContentSize();
}

void Label::setEnabled(bool enabled) {
    if (enabled == enabled_) {
        return;
    }
    enabled_ = enabled;
    setNeedsDisplay();
    resolveMaterialColor();
}

void Label::setHighlighted(bool highlighted) {
    if (highlighted == highlighted_) {
        return;
    }
    highlighted_ = highlighted;
    if (highlightedTextColor_) {
        setNeedsDisplay();
    }
}

void Label::setHighlightedTextColor(std::optional<Color> color) {
    if (color == highlightedTextColor_) {
        return;
    }
    highlightedTextColor_ = std::move(color);
    if (highlighted_) {
        setNeedsDisplay();
    }
}

void Label::setAdjustsFontForContentSizeCategory(bool adjusts) {
    if (adjusts == adjustsFontForContentSizeCategory_) {
        return;
    }
    adjustsFontForContentSizeCategory_ = adjusts;
    if (adjusts) {
        font_ = font_.fontAdjustedForContentSizeCategory(traitCollection());
        setNeedsDisplay();
    }
}

void Label::setAdjustsFontSizeToFitWidth(bool adjusts) {
    if (adjusts == adjustsFontSizeToFitWidth_) {
        return;
    }
    adjustsFontSizeToFitWidth_ = adjusts;
    setNeedsDisplay();
}

void Label::setMinimumScaleFactor(double factor) {
    if (!std::isfinite(factor) || factor < 0 || factor > 1) {
        throw std::invalid_argument("A minimum scale factor lies between 0 and 1");
    }
    minimumScaleFactor_ = factor;
    setNeedsDisplay();
}

void Label::setPreferredMaxLayoutWidth(double width) {
    if (!std::isfinite(width) || width < 0) {
        throw std::invalid_argument("A preferred layout width must be finite and nonnegative");
    }
    preferredMaxLayoutWidth_ = width;
}

double Label::pixelScale() const {
    const double scale = traitCollection().displayScale;
    return scale > 0 ? scale : 1;
}

AttributedString Label::displayedString() const {
    return attributedText_ ? *attributedText_ : AttributedString(text_);
}

bool Label::materialTextColorFollowsTintColor() const {
    for (auto current = superview(); current; current = current->superview()) {
        if (current->textShouldRenderWithTintColor()) {
            return true;
        }
        if (current->stopsVisualEffectSubviewTintPropagation()) {
            return false;
        }
    }
    return false;
}

TextAttributes Label::defaultAttributes() const {
    TextAttributes attributes;
    attributes.font = font_;
    if (const auto tint = contentEffectTintColor()) {
        attributes.foregroundColor = *tint;
    } else if (materialTextColorFollowsTintColor()) {
        attributes.foregroundColor = tintColor();
    } else if (!enabled_) {
        attributes.foregroundColor = Color::tertiaryLabel();
    } else if (highlighted_ && highlightedTextColor_) {
        attributes.foregroundColor = *highlightedTextColor_;
    } else {
        attributes.foregroundColor = textColor_;
    }
    ParagraphStyle paragraph;
    // Natural follows the interface, not the language of the text.
    paragraph.alignment =
        textAlignment_ == TextAlignment::Natural &&
                effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft
            ? TextAlignment::Right
            : textAlignment_;
    paragraph.lineBreakMode = lineBreakMode_;
    paragraph.lineBreakStrategy = lineBreakStrategy_;
    attributes.paragraphStyle = paragraph;
    return attributes;
}

void Label::clearLayouts() {
    layouts_.clear();
    lineSize_.reset();
}

bool Label::fitsInLine(double width) const {
    if (!lineSize_) {
        const auto layout = createLayout(unlimited, unlimited, numberOfLines_, 1);
        constexpr double none = std::numeric_limits<double>::infinity();
        lineSize_ = layout && layout->lines().size() == 1 ? layout->size() : lightmorph::Size{none, none};
    }
    // Text a hair narrower than its place may still wrap.
    return lineSize_->width + 0.01 <= width;
}

std::shared_ptr<const StringLayout>
Label::makeLayout(double width, double height, size_t lines, double fontScale) const {
    for (const auto &cached : layouts_) {
        if (cached.width == width && cached.height == height && cached.lines == lines &&
            cached.fontScale == fontScale) {
            return cached.layout;
        }
    }
    auto layout = createLayout(width, height, lines, fontScale);
    if (layouts_.size() >= 4) {
        layouts_.erase(layouts_.begin());
    }
    layouts_.push_back({width, height, lines, fontScale, layout});
    return layout;
}

std::shared_ptr<const StringLayout>
Label::createLayout(double width, double height, size_t lines, double fontScale) const {
    auto defaults = defaultAttributes();
    if (fontScale != 1) {
        defaults.font = font_.withSize(font_.pointSize() * fontScale);
    }
    typeset::LayoutConstraints constraints;
    constraints.size = {std::clamp(width, 1.0, unlimited), std::clamp(height, 1.0, unlimited)};
    constraints.maximumNumberOfLines = lines;
    return StringLayout::create(
        scaledString(contentEffectString(displayedString()), font_, fontScale),
        traitCollection(),
        constraints,
        defaults
    );
}

// The layout drawn in a size: the label's font, or the largest scale down to the minimum scale
// factor at which the text fits when the label adjusts its font size to fit.
std::shared_ptr<const StringLayout> Label::fittedLayout(lightmorph::Size size, double &fontScale) const {
    fontScale = 1;
    auto layout = makeLayout(size.width, size.height, numberOfLines_, 1);
    if (!layout || !adjustsFontSizeToFitWidth_ || minimumScaleFactor_ <= 0 || minimumScaleFactor_ >= 1 ||
        fits(*layout)) {
        return layout;
    }
    double low = minimumScaleFactor_;
    double high = 1;
    auto best = makeLayout(size.width, size.height, numberOfLines_, low);
    double bestScale = low;
    for (int step = 0; step < 8 && best && fits(*best); ++step) {
        const double middle = (low + high) / 2;
        auto candidate = makeLayout(size.width, size.height, numberOfLines_, middle);
        if (candidate && fits(*candidate)) {
            low = middle;
            best = candidate;
            bestScale = middle;
        } else {
            high = middle;
        }
    }
    fontScale = bestScale;
    return best ? best : layout;
}

lightmorph::Size Label::sizeThatFits(lightmorph::Size size) const {
    if (text_.empty()) {
        return {0, 0};
    }
    double width = unlimited;
    if (numberOfLines_ != 1) {
        if (std::isfinite(size.width) && size.width > 0) {
            width = size.width;
        } else if (preferredMaxLayoutWidth_ > 0) {
            width = preferredMaxLayoutWidth_;
        }
    }
    lightmorph::Size measured;
    if (fitsInLine(width)) {
        measured = *lineSize_;
    } else if (const auto layout = makeLayout(width, unlimited, numberOfLines_, 1)) {
        measured = layout->size();
    }
    const double scale = pixelScale();
    return {std::ceil(measured.width * scale) / scale, std::ceil(measured.height * scale) / scale};
}

lightmorph::Size Label::intrinsicContentSize() const {
    return sizeThatFits({preferredMaxLayoutWidth_, unlimited});
}

lightmorph::Rect Label::textRectForBounds(lightmorph::Rect bounds, size_t numberOfLines) const {
    if (text_.empty()) {
        return {bounds.origin.x, bounds.origin.y, 0, 0};
    }
    const auto layout = makeLayout(bounds.size.width, bounds.size.height, numberOfLines, 1);
    if (!layout) {
        return {bounds.origin.x, bounds.origin.y, 0, 0};
    }
    const double scale = pixelScale();
    const auto measured = layout->size();
    return {
        bounds.origin.x,
        bounds.origin.y,
        std::min(bounds.size.width, std::ceil(measured.width * scale) / scale),
        std::ceil(measured.height * scale) / scale
    };
}

// Baselines are measured from text laid out at the top of the bounds, without vertical centering.
double Label::firstBaselineOffsetFromTop() const {
    const auto layout = makeLayout(bounds().size.width, bounds().size.height, numberOfLines_, 1);
    const double scale = pixelScale();
    if (!layout || layout->lines().empty()) {
        return std::round(font_.ascender() * scale) / scale;
    }
    return std::round(layout->lines().front().baseline.y * scale) / scale;
}

double Label::lastBaselineOffsetFromTop() const {
    const auto layout = makeLayout(bounds().size.width, bounds().size.height, numberOfLines_, 1);
    const double scale = pixelScale();
    if (!layout || layout->lines().empty()) {
        return std::round(font_.ascender() * scale) / scale;
    }
    return std::round(layout->lines().back().baseline.y * scale) / scale;
}

void Label::setNeedsDisplay() {
    clearLayouts();
    needsDisplay_ = true;
    setNeedsLayout();
}

void Label::layoutSubviews() {
    View::layoutSubviews();
    if (const bool follows = materialTextColorFollowsTintColor(); follows != lastMaterialFollowsTint_) {
        lastMaterialFollowsTint_ = follows;
        clearLayouts();
        needsDisplay_ = true;
    }
    // The label draws for the bounds where an animation ends, and that text keeps its shape on the way.
    const double anchor = alignmentAnchor();
    layer()->setContentGravity(
        anchor == 0   ? lightmorph::ContentGravity::Left
        : anchor == 1 ? lightmorph::ContentGravity::Right
                      : lightmorph::ContentGravity::Center
    );
    const auto size = detail::ViewAnimationState::targetBounds(*this).value_or(bounds()).size;
    const double scale = pixelScale();
    if (!needsDisplay_ && scale == drawnScale_ && size.height == drawnSize_.height) {
        // A line with room to spare is the same picture in another width: the gravity takes it to its
        // place, as long as that is on whole pixels.
        const double shift = anchor * (size.width - drawnSize_.width) * scale;
        if (size.width == drawnSize_.width ||
            (drawnLayout_ && !transition_ && std::abs(shift - std::round(shift)) < 1e-6 &&
             fitsInLine(std::min(size.width, drawnSize_.width)))) {
            return;
        }
    }
    needsDisplay_ = false;
    drawnSize_ = size;
    drawnScale_ = scale;
    drawnLayout_.reset();
    drawnOffset_ = 0;
    if (text_.empty()) {
        transition_.reset();
    }
    if (text_.empty() || size.width <= 0 || size.height <= 0) {
        setLayerContents(nullptr);
        return;
    }
    double fontScale = 1;
    drawnLayout_ = fittedLayout(size, fontScale);
    if (!drawnLayout_) {
        setLayerContents(nullptr);
        return;
    }
    // The text rectangle is centered vertically in the bounds on a whole pixel, halves rounding
    // down the screen, and the first baseline lies on a pixel.
    const double textHeight = std::ceil(drawnLayout_->size().height * scale) / scale;
    const double top = std::floor((size.height - textHeight) / 2 * scale + 0.5) / scale;
    const double baseline = drawnLayout_->lines().empty() ? 0 : drawnLayout_->lines().front().baseline.y;
    drawnOffset_ = top + std::round(baseline * scale) / scale - baseline;
    if (transition_) {
        setLayerContents(nullptr);
        transition_->arrive(*layer(), {drawnLayout_, text_, size, drawnOffset_, alignmentAnchor(), scale});
        animatableDataDidChange();
        return;
    }
    const auto image = drawnLayout_->image(size, scale, {0, drawnOffset_});
    setLayerContents(image ? image->makeContent() : nullptr);
}

void Label::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    // Layouts resolve dynamic colors and fonts with the traits.
    clearLayouts();
    const auto &traits = traitCollection();
    // A color resolves to a material only in some traits.
    if (previous.hasDifferentColorAppearance(traits)) {
        resolveMaterialColor();
    }
    const bool changesTelevision = detail::isTelevision(traits) != detail::isTelevision(previous);
    if (changesTelevision || (adjustsFontForContentSizeCategory_ &&
                              (traits.preferredContentSizeCategory != previous.preferredContentSizeCategory ||
                               traits.userInterfaceIdiom != previous.userInterfaceIdiom))) {
        font_ = font_.fontAdjustedForContentSizeCategory(traits);
        if (attributedText_) {
            AttributedString adjusted;
            for (const auto &run : attributedText_->runs()) {
                auto attributes = run.attributes;
                if (attributes.font) {
                    attributes.font = attributes.font->fontAdjustedForContentSizeCategory(traits);
                }
                adjusted.append(run.text, attributes);
            }
            attributedText_ = std::move(adjusted);
        }
        setNeedsDisplay();
        invalidateIntrinsicContentSize();
        return;
    }
    if (previous.hasDifferentColorAppearance(traits) || previous.displayScale != traits.displayScale ||
        previous.layoutDirection != traits.layoutDirection) {
        setNeedsDisplay();
    }
}

// Invalidates display when effectiveTextColorFollowsTintColor is true.
void Label::tintColorDidChange() {
    View::tintColorDidChange();
    if (materialTextColorFollowsTintColor()) {
        setNeedsDisplay();
    }
}

void Label::ancestorVisualEffectTintModeDidChange() {
    resolveMaterialColor();
    setNeedsDisplay();
}

// Under content effects or an ancestor visual effect's textShouldRenderWithTintColor, the text draws in the
// effect's tint, runs with their own color included.
AttributedString Label::contentEffectString(const AttributedString &string) const {
    const auto tint =
        contentEffectTintColor().has_value()
            ? contentEffectTintColor()
            : (materialTextColorFollowsTintColor() ? std::optional<Color>(tintColor()) : std::nullopt);
    if (!tint) {
        return string;
    }
    AttributedString result;
    for (const auto &run : string.runs()) {
        auto attributes = run.attributes;
        attributes.foregroundColor = *tint;
        result.append(run.text, attributes);
    }
    return result;
}

bool Label::autoApplyMonochromaticVCM() const {
    return false;
}

MonochromaticTreatment Label::supportedTreatmentForTreatment(MonochromaticTreatment treatment) const {
    if (treatment == MonochromaticTreatment::None) {
        return MonochromaticTreatment::None;
    }
    return MonochromaticTreatment::VibrantColorMatrix;
}

// Invalidates the material color and the treatment.
void Label::monochromaticTreatmentStateDidChange() {
    resolveMaterialColor();
    invalidateMonochromaticTreatment();
}

// A label rendering with a treatment re-evaluates what it supports, which its content decides.
void Label::invalidateMonochromaticTreatment() {
    if (shouldRenderWithMonochromatic()) {
        reevaluateSupportedMonochromaticTreatment();
    }
}

void Label::resolveMaterialColor() {
    const auto previousTint = contentEffectTintColor();
    std::vector<VibrancyEffect> effects;
    if (shouldRenderWithMonochromatic()) {
        if (const auto effect = monochromaticContentEffect()) {
            effects.push_back(*effect);
        }
    } else if (!materialTextColorFollowsTintColor() && shouldAdaptToMaterials()) {
        const auto &color = enabled_ ? textColor_ : Color::tertiaryLabel();
        const auto material = color.resolvedMaterial(traitCollection());
        if (material && supportedTreatmentForTreatment(MonochromaticTreatment::VibrantColorMatrix) ==
                            MonochromaticTreatment::VibrantColorMatrix) {
            effects.push_back(*material);
        }
    }
    setContentEffects(std::move(effects));
    if (contentEffectTintColor() != previousTint) {
        setNeedsDisplay();
    }
}
} // namespace morphglass
