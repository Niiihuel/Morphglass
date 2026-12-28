//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Interactions/FlexInteraction/FlexInteraction.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Configuration/BehaviorSettings/BehaviorSettings.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Interactions/PointerInteraction/PointerInteraction.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Views/LabeledContent/LabeledContent.h"
#include "Morphglass/Views/Picker/Picker.h"
#include "Source/Events/FocusSystem/Internal/FocusLift.h"
#include "Source/Views/Button/Internal/Text.h"
#include "Source/Views/Button/Internal/ContentTransition.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Scene/ImageContent.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace morphglass {
namespace {
// Between the title and the indicator of a menu.
constexpr double indicatorGap = 4;

uint64_t contentKey(ControlState state) {
    auto value = static_cast<uint64_t>(state);
    constexpr auto highlightedBit = static_cast<uint64_t>(ControlState::Highlighted);
    constexpr auto disabledBit = static_cast<uint64_t>(ControlState::Disabled);
    if ((value & highlightedBit) != 0 && (value & disabledBit) != 0) {
        value &= ~disabledBit;
    }
    return value;
}

lightmorph::Rect inset(lightmorph::Rect rect, ButtonInsets insets) {
    return {
        rect.origin.x + insets.left,
        rect.origin.y + insets.top,
        std::max(0.0, rect.size.width - insets.left - insets.right),
        std::max(0.0, rect.size.height - insets.top - insets.bottom)
    };
}

void validate(ButtonInsets insets) {
    if (!std::isfinite(insets.top) || !std::isfinite(insets.left) || !std::isfinite(insets.bottom) ||
        !std::isfinite(insets.right)) {
        throw std::invalid_argument("Button insets must be finite");
    }
}

// A title's size rounded up to display pixels.
lightmorph::Size textSize(
    const std::optional<std::string> &text,
    double fontSize,
    FontWeight weight,
    double scale,
    size_t lines = 1,
    const std::optional<Font> &font = std::nullopt
) {
    if (!text || text->empty()) {
        return {};
    }
    const auto size = detail::button::measureText(*text, fontSize, weight, lines, font);
    const double pixel = scale > 0 ? scale : 1;
    return {std::ceil(size.width * pixel) / pixel, std::ceil(size.height * pixel) / pixel};
}

// Floors a coordinate value to the view's display pixel grid.
double floorToViewScale(double value, double scale) {
    return scale > 0 ? std::floor(value * scale) / scale : std::floor(value);
}

ButtonTitleAlignment resolvedTitleAlignment(
    const ButtonConfiguration &configuration, bool hasTitle, bool hasSubtitle, bool hasImage
) {
    if (!hasTitle && !hasSubtitle) {
        return ButtonTitleAlignment::Automatic;
    }
    if (configuration.titleAlignment != ButtonTitleAlignment::Automatic) {
        return hasTitle && hasSubtitle ? configuration.titleAlignment : ButtonTitleAlignment::Automatic;
    }
    if (!(hasTitle && hasSubtitle) || !hasImage) {
        return ButtonTitleAlignment::Automatic;
    }
    switch (configuration.imagePlacement) {
        case ButtonImagePlacement::Leading:
            return ButtonTitleAlignment::Leading;
        case ButtonImagePlacement::Trailing:
            return ButtonTitleAlignment::Trailing;
        case ButtonImagePlacement::Top:
        case ButtonImagePlacement::Bottom:
            return ButtonTitleAlignment::Center;
    }
    return ButtonTitleAlignment::Automatic;
}

std::shared_ptr<Label> makeTextLabel() {
    auto label = std::make_shared<Label>();
    label->setUserInteractionEnabled(false);
    label->setLineBreakMode(LineBreakMode::TruncatingTail);
    return label;
}

// Shows the text in the label and draws it at once, so a transition can start from the result.
void updateTextLabel(
    Label &label, const std::optional<std::string> &text, Font font, lightmorph::Color color
) {
    label.setFont(std::move(font));
    label.setTextColor(Color(color));
    label.setText(text.value_or(std::string{}));
    // The layer may still show an interrupted transition's blend.
    label.setNeedsDisplay();
    label.layoutIfNeeded();
}

// The pixels the label shows. A configuration transition cross-dissolves the label's layer
// content during a fade transition, and the label draws the target again when
// its text or geometry next changes.
std::shared_ptr<const Image> labelContentImage(const Label &label) {
    const auto content = std::dynamic_pointer_cast<lightmorph::ImageContent>(label.layer()->content());
    return content ? Image::fromSource(content->source(), content->scale()) : nullptr;
}

void setLabelContentImage(Label &label, const std::shared_ptr<const Image> &image) {
    label.layer()->setContent(image ? image->makeContent() : nullptr);
}

bool includes(ControlEvent events, ControlEvent event) {
    return (static_cast<uint32_t>(events) & static_cast<uint32_t>(event)) != 0;
}

bool isDark(const TraitCollection &traits) {
    return traits.userInterfaceStyle == UserInterfaceStyle::Dark;
}

// The configuration style's foreground when the configuration sets none.
Color styleForegroundColor(ButtonConfiguration::Style style, const Color &tint) {
    switch (style) {
        case ButtonConfiguration::Style::Filled:
        case ButtonConfiguration::Style::ProminentGlass:
        case ButtonConfiguration::Style::ProminentClearGlass:
            // The tint of a television is white in the dark.
            return Color::dynamic([tint](const TraitCollection &traits) {
                const auto background = tint.components(traits);
                return traits.userInterfaceIdiom == UserInterfaceIdiom::TV &&
                               std::min({background.red, background.green, background.blue}) > 0.9f
                           ? Color::black()
                           : Color::white();
            });
        case ButtonConfiguration::Style::Gray:
        case ButtonConfiguration::Style::Glass:
        case ButtonConfiguration::Style::ClearGlass:
            return Color::label();
        default:
            return tint;
    }
}

// The material of a glass style.
std::optional<GlassEffectStyle> glassStyle(ButtonConfiguration::Style style) {
    switch (style) {
        case ButtonConfiguration::Style::Glass:
        case ButtonConfiguration::Style::ProminentGlass:
            return GlassEffectStyle::Regular;
        case ButtonConfiguration::Style::ClearGlass:
        case ButtonConfiguration::Style::ProminentClearGlass:
            return GlassEffectStyle::Clear;
        default:
            return std::nullopt;
    }
}

// Neutral disabled foreground color for system buttons across light/dark and contrast modes.
Color systemDisabledColor() {
    static const Color color = Color::dynamic([](const TraitCollection &traits) {
        const bool high = traits.accessibilityContrast == AccessibilityContrast::High;
        if (isDark(traits)) {
            return Color::withWhite(high ? 0.686f : 0.550f, 0.35f);
        }
        return Color::withWhite(high ? 0.449f : 0.524f, 0.45f);
    });
    return color;
}

// Dark-appearance highlights draw white over the color with `amount` opacity.
lightmorph::Color overlayingWhite(lightmorph::Color color, float amount) {
    const float alpha = color.alpha + amount * (1 - color.alpha);
    if (alpha <= 0) {
        return color;
    }
    const auto channel = [&](float value) { return (value * color.alpha * (1 - amount) + amount) / alpha; };
    return {channel(color.red), channel(color.green), channel(color.blue), alpha};
}
} // namespace

struct Button::Content {
    std::optional<std::string> title;
    std::optional<Color> titleColor;
    std::shared_ptr<const Image> image;
    std::shared_ptr<const Image> background;
};

// What the configuration has for a hand, in the sizes of a television where it has none of its own.
struct Button::Measures {
    ButtonInsets insets;
    double fontSize = 0;
    double subtitleFontSize = 0;
    double titlePadding = 0;
    FontWeight weight = FontWeight::Regular;
    // Half the height of one with a single line, which one with a subtitle keeps.
    double cornerRadius = 0;
};

struct Button::Geometry {
    lightmorph::Rect title;
    lightmorph::Rect image;
    lightmorph::Rect subtitle;
    lightmorph::Rect indicator;
};

void ButtonConfiguration::setButtonSize(Size size) {
    buttonSize = size;
    fontSize = size == Size::Mini || size == Size::Small ? 15 : 17;
    switch (size) {
        case Size::Mini:
        case Size::Small:
            contentInsets = {5, 10, 5, 10};
            break;
        case Size::Medium:
            contentInsets = {7, 12, 7, 12};
            break;
        case Size::Large:
            contentInsets = {15, 20, 15, 20};
            break;
    }
}

struct Button::Storage {
    ButtonType type;
    std::map<uint64_t, Content> contents;
    ButtonInsets contentInsets;
    ButtonInsets titleInsets;
    ButtonInsets imageInsets;
    ButtonHorizontalAlignment horizontal = ButtonHorizontalAlignment::Center;
    ButtonVerticalAlignment vertical = ButtonVerticalAlignment::Center;
    bool toggles = false;
    bool automaticallyUpdates = true;
    bool needsConfigurationUpdate = false;
    bool updatingConfiguration = false;
    bool dirtyText = true;
    bool touchHasHighlighted = false;
    bool animateConfiguration = false;
    // How far the animation is that the tint changes with.
    std::function<double(double)> tintCurve;
    bool hasDisplayedContent = false;
    // The configuration's image in the size of its title, and what it was made from.
    std::shared_ptr<const Image> sizedImage;
    std::shared_ptr<const Image> sizedImageSource;
    double sizedImageFontSize = 0;
    double feedbackAlpha = 1;
    double feedbackFrom = 1;
    double feedbackTarget = 1;
    bool feedbackAnimating = false;
    std::optional<double> feedbackStart;
    bool configurationAnimating = false;
    std::optional<double> configurationStart;
    // That of the animation it is part of. Empty for its own.
    std::function<double(double)> configurationCurve;
    detail::button::ContentTransition titleTransition;
    detail::button::ContentTransition subtitleTransition;
    detail::button::ContentTransition imageTransition;
    detail::button::ContentTransition indicatorTransition;
    double imageAlphaFrom = 1;
    double imageAlphaTarget = 1;
    lightmorph::Color backgroundFrom;
    lightmorph::Color backgroundTarget;

    bool needsLegacyContentUpdate = false;
    ButtonInsets internalTitleInsets;
    double fontSize;
    FontWeight fontWeight = FontWeight::Regular;
    std::optional<ButtonConfiguration> configuration;
    ConfigurationUpdateHandler updateHandler;
    PointerStyleProvider pointerStyleProvider;
    std::shared_ptr<View> background;
    std::shared_ptr<VisualEffectView> glass;
    bool glassHidden = false;
    lightmorph::Color displayedBackground{0, 0, 0, 0};
    std::shared_ptr<FlexInteraction> flex;
    std::shared_ptr<ImageView> backgroundImage;
    std::shared_ptr<ImageView> image;
    // From the first time that there is one.
    std::shared_ptr<ImageView> indicator;
    std::shared_ptr<Label> title;
    std::shared_ptr<Label> subtitle;
    lightmorph::Size titleRasterSize;
    lightmorph::Size subtitleRasterSize;
    std::shared_ptr<const Image> templateImage;
    lightmorph::Color templateColor;
    std::shared_ptr<const Image> tintedTemplateImage;

    // Template images draw in the foreground color; the tinted copy is kept until the image or
    // color changes.
    std::shared_ptr<const Image> tinted(const std::shared_ptr<const Image> &image, lightmorph::Color color) {
        if (!image || !image->rendersAsTemplate()) {
            return image;
        }
        if (templateImage != image || templateColor != color || !tintedTemplateImage) {
            templateImage = image;
            templateColor = color;
            tintedTemplateImage = image->withTintColor(Color(color));
        }
        return tintedTemplateImage;
    }

    Content &contentForSetting(ControlState state) {
        const auto found = contents.find(contentKey(state));
        if (found != contents.end()) {
            return found->second;
        }
        return contents[static_cast<uint64_t>(state)];
    }

    void removeEmptyContent(ControlState state) {
        const auto found = contents.find(contentKey(state));
        if (found != contents.end()) {
            const auto &content = found->second;
            if (!content.title && !content.titleColor && !content.image && !content.background) {
                contents.erase(static_cast<uint64_t>(state));
            }
        }
    }

    template <typename T> T resolve(T Content::*field, ControlState state) const {
        const auto found = contents.find(contentKey(state));
        if (found != contents.end() && found->second.*field) {
            return found->second.*field;
        }
        const auto normal = contents.find(0);
        return normal != contents.end() ? normal->second.*field : T{};
    }
};

Button::Button(ButtonType type) : storage_(std::make_unique<Storage>()) {
    storage_->type = type;
    storage_->fontSize = type == ButtonType::Custom ? 18 : 15;
    // The close type (7) enables the pointer interaction.
    if (type == ButtonType::Close) {
        enablePointerInteractionWhenCreated();
    }
}

Button::~Button() = default;

ButtonType Button::buttonType() const {
    return storage_->type;
}

void Button::invalidateContent() {
    storage_->dirtyText = true;
    if (!storage_->updatingConfiguration) {
        storage_->needsConfigurationUpdate = true;
    }
    setNeedsLayout();
    invalidateIntrinsicContentSize();
}

void Button::setTitle(std::optional<std::string> title, ControlState state) {
    storage_->contentForSetting(state).title = std::move(title);
    storage_->removeEmptyContent(state);
    updatePressFeedback();
    storage_->needsLegacyContentUpdate = true;
    invalidateContent();
}

std::optional<std::string> Button::titleForState(ControlState state) const {
    return storage_->resolve(&Content::title, state);
}

std::optional<std::string> Button::currentTitle() const {
    if (menuSelection_) {
        return menuSelection_->title();
    }
    return titleForState(state());
}

std::optional<std::string> Button::displayedTitle() const {
    if (menuSelection_) {
        return currentTitle();
    }
    if (storage_->configuration && storage_->configuration->title) {
        return storage_->configuration->title;
    }
    return titleForState(state());
}

void Button::setTitleColor(std::optional<Color> color, ControlState state) {
    storage_->contentForSetting(state).titleColor = std::move(color);
    storage_->removeEmptyContent(state);
    invalidateContent();
}

std::optional<Color> Button::titleColorForState(ControlState state) const {
    if (auto color = storage_->resolve(&Content::titleColor, state)) {
        return color;
    }
    if (buttonType() == ButtonType::Custom) {
        return Color::white();
    }
    return (static_cast<uint64_t>(state) & 2) == 0 ? tintColor() : systemDisabledColor();
}

lightmorph::Color Button::displayedTitleColor() const {
    const auto &traits = traitCollection();
    if (const auto &config = storage_->configuration) {
        const auto style = displayedStyle();
        if (isLifted()) {
            return Color::label().components(traits);
        }
        auto color =
            config->foregroundColor.value_or(styleForegroundColor(style, tintColor())).components(traits);
        if (!storage_->automaticallyUpdates) {
            return color;
        }
        if (!looksEnabled()) {
            if (!config->foregroundColor) {
                return Color::tertiaryLabel().components(traits);
            }
            color.alpha *= .3f;
        } else if (isHighlighted() && style == ButtonConfiguration::Style::Glass) {
            color.alpha *= isDark(traits) ? 1 : .75f;
        } else if (isHighlighted() && !glassStyle(style)) {
            // In light appearance fade the foreground; in dark appearance lighten tinted foregrounds
            // while leaving Gray labels unchanged.
            if (!isDark(traits) || style == ButtonConfiguration::Style::Filled) {
                color.alpha *= .75f;
            } else if (style == ButtonConfiguration::Style::Plain) {
                color = overlayingWhite(color, .2f);
            } else if (style == ButtonConfiguration::Style::Tinted) {
                color = overlayingWhite(color, .1f);
            }
        }
        return color;
    }
    return currentTitleColor().components(traits);
}

Color Button::currentTitleColor() const {
    return *titleColorForState(state());
}

void Button::setImage(std::shared_ptr<const Image> image, ControlState state) {
    storage_->contentForSetting(state).image = std::move(image);
    storage_->removeEmptyContent(state);
    updatePressFeedback();
    storage_->needsLegacyContentUpdate = true;
    invalidateContent();
}

std::shared_ptr<const Image> Button::imageForState(ControlState state) const {
    return storage_->resolve(&Content::image, state);
}

std::shared_ptr<const Image> Button::currentImage() const {
    if (menuSelection_ && menuSelection_->image()) {
        return menuSelection_->image();
    }
    return imageForState(state());
}

std::shared_ptr<const Image> Button::displayedImage() const {
    if (menuSelection_ && menuSelection_->image()) {
        return menuSelection_->image();
    }
    auto &s = *storage_;
    if (!s.configuration || !s.configuration->image) {
        return imageForState(state());
    }
    const auto &image = s.configuration->image;
    const auto *own = image->symbolConfiguration();
    if (!own || traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Mac) {
        return image;
    }
    // A symbol goes with the title unless it has a size of its own.
    const double size = scaledFontSize(measures().fontSize);
    if (s.sizedImageSource != image || s.sizedImageFontSize != size) {
        const auto preferred = ImageSymbolConfiguration::withPointSize(
            size, ImageSymbolWeight::Regular, ImageSymbolScale::Large
        );
        s.sizedImage = image->withConfiguration(preferred.applying(*own));
        s.sizedImageSource = image;
        s.sizedImageFontSize = size;
    }
    return s.sizedImage;
}

double Button::scaledFontSize(double size) const {
    const auto &traits = traitCollection();
    const auto category = traits.preferredContentSizeCategory;
    if (category == ContentSizeCategory::Unspecified || category == ContentSizeCategory::Large) {
        return size;
    }
    const auto style = size <= 13   ? FontTextStyle::Footnote
                       : size <= 15 ? FontTextStyle::Subheadline
                                    : FontTextStyle::Body;
    if (size == Font::preferredFont(style).pointSize()) {
        return Font::preferredFont(style, traits).pointSize();
    }
    return FontMetrics(style).scaledFont(Font::systemFont(size), traits).pointSize();
}

std::shared_ptr<const Image> Button::indicatorImage() const {
    using Indicator = ButtonConfiguration::Indicator;
    const auto &config = storage_->configuration;
    if (!config || config->indicator == Indicator::None ||
        (config->indicator == Indicator::Automatic && !(storage_->toggles && primaryMenu_ && menu_))) {
        return nullptr;
    }
    return Image::systemNamed(
        "chevron.up.chevron.down",
        ImageSymbolConfiguration::withPointSize(
            scaledFontSize(measures().fontSize), ImageSymbolWeight::Regular, ImageSymbolScale::Small
        )
    );
}

bool Button::looksEnabled() const {
    return isEnabled() && tintAdjustmentMode() != TintAdjustmentMode::Dimmed;
}

ButtonConfiguration::Style Button::displayedStyle() const {
    using Style = ButtonConfiguration::Style;
    // Its plate is the one that comes with the focus.
    const auto style = isLifted() ? Style::Plain : storage_->configuration->style;
    if (isLifted() || !isSelected() || !storage_->automaticallyUpdates) {
        return style;
    }
    switch (style) {
        case Style::Plain:
        case Style::Gray:
            return Style::Tinted;
        case Style::Tinted:
            return Style::Filled;
        case Style::Glass:
            return Style::ProminentGlass;
        case Style::ClearGlass:
            return Style::ProminentClearGlass;
        default:
            return style;
    }
}

void Button::setBackgroundImage(std::shared_ptr<const Image> image, ControlState state) {
    storage_->contentForSetting(state).background = std::move(image);
    storage_->removeEmptyContent(state);
    invalidateContent();
}

std::shared_ptr<const Image> Button::backgroundImageForState(ControlState state) const {
    return storage_->resolve(&Content::background, state);
}

std::shared_ptr<const Image> Button::currentBackgroundImage() const {
    return backgroundImageForState(state());
}

void Button::setTitleFontSize(double size) {
    if (!std::isfinite(size) || size <= 0) {
        throw std::invalid_argument("Button font size must be positive and finite");
    }
    storage_->fontSize = size;
    invalidateContent();
}

void Button::setConfiguration(std::optional<ButtonConfiguration> configuration) {
    if (configuration) {
        validate(configuration->contentInsets);
        for (double value : {configuration->fontSize, configuration->subtitleFontSize}) {
            if (!std::isfinite(value) || value <= 0) {
                throw std::invalid_argument("Button configuration font size must be positive and finite");
            }
        }
        for (double value :
             {configuration->imagePadding,
              configuration->titlePadding,
              configuration->cornerRadius.value_or(0)}) {
            if (!std::isfinite(value) || value < 0) {
                throw std::invalid_argument("Button configuration spacing must be nonnegative and finite");
            }
        }
    }
    const bool changesProvider = storage_->configuration.has_value() != configuration.has_value();
    storage_->configuration = std::move(configuration);
    if (changesProvider) {
        storage_->animateConfiguration = false;
        storage_->configurationAnimating = false;
        storage_->titleTransition.clear();
        storage_->subtitleTransition.clear();
        storage_->imageTransition.clear();
        storage_->indicatorTransition.clear();
        updatePressFeedback();
    }
    storage_->needsLegacyContentUpdate = false;
    invalidateContent();
}

std::optional<ButtonConfiguration> Button::configuration() const {
    return storage_->configuration;
}

void Button::setConfigurationUpdateHandler(ConfigurationUpdateHandler handler) {
    storage_->updateHandler = std::move(handler);
    setNeedsUpdateConfiguration();
}

void Button::setNeedsUpdateConfiguration() {
    storage_->needsConfigurationUpdate = true;
    setNeedsLayout();
}

void Button::updateConfiguration() {
    if (const auto handler = storage_->updateHandler) {
        handler(std::static_pointer_cast<Button>(shared_from_this()));
    }
}

Button::Measures Button::measures() const {
    using Size = ButtonConfiguration::Size;
    const auto &config = *storage_->configuration;
    Measures result{
        config.contentInsets,
        config.fontSize,
        config.subtitleFontSize,
        config.titlePadding,
        FontWeight::Regular,
        config.buttonSize == Size::Large    ? 25.0
        : config.buttonSize == Size::Medium ? 17.0
                                            : 14.0
    };
    if (traitCollection().userInterfaceIdiom != UserInterfaceIdiom::TV) {
        return result;
    }
    ButtonConfiguration standard;
    standard.setButtonSize(config.buttonSize);
    result.weight = FontWeight::Medium;
    if (config.contentInsets == standard.contentInsets) {
        result.insets = {12, 30, 12, 30};
    }
    if (config.fontSize == standard.fontSize) {
        result.fontSize = 29;
    }
    if (config.subtitleFontSize == standard.subtitleFontSize) {
        result.subtitleFontSize = 25;
    }
    result.titlePadding = std::max(result.titlePadding, 1.0);
    result.cornerRadius = config.subtitle && !config.subtitle->empty() ? 33 : 29.5;
    return result;
}

bool Button::isLifted() const {
    return traitCollection().userInterfaceIdiom == UserInterfaceIdiom::TV && isFocused();
}

void Button::ensureSubviews() {
    if (storage_->background) {
        return;
    }
    storage_->background = std::make_shared<View>();
    storage_->background->setUserInteractionEnabled(false);
    storage_->background->setClipsToBounds(true);
    storage_->backgroundImage = std::make_shared<ImageView>();
    storage_->image = std::make_shared<ImageView>();
    storage_->title = makeTextLabel();
    storage_->subtitle = makeTextLabel();
    addSubview(storage_->background);
    addSubview(storage_->backgroundImage);
    addSubview(storage_->image);
    addSubview(storage_->title);
    addSubview(storage_->subtitle);
}

std::shared_ptr<ImageView> Button::imageView() {
    ensureSubviews();
    return storage_->image;
}

std::shared_ptr<Label> Button::titleLabel() {
    ensureSubviews();
    return storage_->title;
}

std::shared_ptr<Label> Button::subtitleLabel() {
    ensureSubviews();
    return storage_->subtitle;
}

lightmorph::Rect Button::backgroundRectForBounds(lightmorph::Rect rect) const {
    return rect;
}

lightmorph::Rect Button::contentRectForBounds(lightmorph::Rect rect) const {
    if (storage_->configuration) {
        auto insets = measures().insets;
        if (layoutsRightToLeft()) {
            std::swap(insets.left, insets.right);
        }
        return inset(rect, insets);
    }
    auto insets = storage_->contentInsets;
    insets.top += storage_->internalTitleInsets.top;
    insets.bottom += storage_->internalTitleInsets.bottom;
    return inset(rect, insets);
}

Button::Geometry Button::contentGeometry(lightmorph::Rect content) const {
    Geometry result;
    const auto &config = storage_->configuration;
    const auto measures = config ? this->measures() : Measures{};
    auto title = titleSize();
    auto subtitle = config ? textSize(
                                 config->subtitle,
                                 scaledFontSize(measures.subtitleFontSize),
                                 measures.weight,
                                 traitCollection().displayScale
                             )
                           : lightmorph::Size{};
    const auto image = displayedImage();
    auto imageSize = image ? image->size() : lightmorph::Size{};
    auto horizontal = storage_->horizontal;
    if (horizontal == ButtonHorizontalAlignment::Leading) {
        horizontal =
            layoutsRightToLeft() ? ButtonHorizontalAlignment::Right : ButtonHorizontalAlignment::Left;
    } else if (horizontal == ButtonHorizontalAlignment::Trailing) {
        horizontal =
            layoutsRightToLeft() ? ButtonHorizontalAlignment::Left : ButtonHorizontalAlignment::Right;
    }
    if (config) {
        const auto indicator = indicatorImage();
        const auto indicatorSize = indicator ? indicator->size() : lightmorph::Size{};
        // It is at the end of the button, and the rest is laid out in the room that leaves.
        const double indicatorX =
            content.origin.x + (layoutsRightToLeft() ? 0 : content.size.width - indicatorSize.width);
        if (indicator) {
            content.size.width = std::max(0.0, content.size.width - indicatorSize.width - indicatorGap);
            if (layoutsRightToLeft()) {
                content.origin.x += indicatorSize.width + indicatorGap;
            }
        }
        const bool stacked = config->imagePlacement == ButtonImagePlacement::Top ||
                             config->imagePlacement == ButtonImagePlacement::Bottom;
        // A title that does not fit is cut short, but not for a rounding error.
        const double room =
            content.size.width - (stacked || !image ? 0 : imageSize.width + config->imagePadding);
        for (auto *line : {&title, &subtitle}) {
            if (line->width > room + 0.5) {
                line->width = std::max(0.0, room);
            }
        }
        const double titleGap = title.height > 0 && subtitle.height > 0 ? measures.titlePadding : 0;
        const lightmorph::Size text{
            std::max(title.width, subtitle.width), title.height + subtitle.height + titleGap
        };
        double imageGap = image && text.height > 0 ? config->imagePadding : 0;
        if (horizontal == ButtonHorizontalAlignment::Fill && !stacked && image && text.height > 0) {
            // The title goes to one end and the image to the other.
            imageGap = std::max(imageGap, content.size.width - imageSize.width - text.width);
        }
        lightmorph::Size group{
            stacked ? std::max(imageSize.width, text.width) : imageSize.width + text.width + imageGap,
            stacked ? imageSize.height + text.height + imageGap : std::max(imageSize.height, text.height)
        };
        double x = content.origin.x + (content.size.width - group.width) / 2;
        double y = content.origin.y + (content.size.height - group.height) / 2;
        if (horizontal == ButtonHorizontalAlignment::Left) {
            x = content.origin.x;
        } else if (horizontal == ButtonHorizontalAlignment::Right) {
            x = content.origin.x + content.size.width - group.width;
        }
        if (storage_->vertical == ButtonVerticalAlignment::Top) {
            y = content.origin.y;
        } else if (storage_->vertical == ButtonVerticalAlignment::Bottom) {
            y = content.origin.y + content.size.height - group.height;
        }
        result.indicator = {
            indicatorX,
            floorToViewScale(y + (group.height - indicatorSize.height) / 2, traitCollection().displayScale),
            indicatorSize.width,
            indicatorSize.height
        };
        double textX = x;
        double textY = y;
        result.image = {x, y, imageSize.width, imageSize.height};
        if (stacked) {
            result.image.origin.x += (group.width - imageSize.width) / 2;
            textX += (group.width - text.width) / 2;
            if (config->imagePlacement == ButtonImagePlacement::Top) {
                textY += imageSize.height + imageGap;
            } else {
                result.image.origin.y += text.height + imageGap;
            }
        } else {
            const double scale = traitCollection().displayScale;
            if (scale > 0 && storage_->vertical == ButtonVerticalAlignment::Center) {
                // Align the group to a display pixel, then center the shorter item within it.
                const double origin = floorToViewScale(y, scale);
                const double difference = std::round((text.height - imageSize.height) * scale / 2) / scale;
                result.image.origin.y =
                    origin + std::max(0.0, difference) - (image ? image->alignmentRise() : 0);
                textY = origin - std::min(0.0, difference);
            } else {
                result.image.origin.y += (group.height - imageSize.height) / 2;
                textY += (group.height - text.height) / 2;
            }
            const bool imageFirst =
                (config->imagePlacement == ButtonImagePlacement::Leading) != layoutsRightToLeft();
            if (imageFirst) {
                textX += imageSize.width + imageGap;
            } else {
                result.image.origin.x += text.width + imageGap;
            }
        }
        double titleOffset = 0;
        double subtitleOffset = 0;
        if (title.height > 0 && subtitle.height > 0) {
            const auto alignment = resolvedTitleAlignment(*config, true, true, image != nullptr);
            double offset = 0;
            if (alignment == ButtonTitleAlignment::Center) {
                offset = std::abs(title.width - subtitle.width) * 0.5;
            } else if (layoutsRightToLeft() != (alignment == ButtonTitleAlignment::Trailing)) {
                offset = std::abs(title.width - subtitle.width);
            }
            offset = floorToViewScale(offset, traitCollection().displayScale);
            if (title.width >= subtitle.width) {
                subtitleOffset = offset;
            } else {
                titleOffset = offset;
            }
        }
        result.title = {textX + titleOffset, textY, title.width, title.height};
        result.subtitle = {
            textX + subtitleOffset, textY + title.height + titleGap, subtitle.width, subtitle.height
        };
        return result;
    }
    const auto imageArea = inset(content, storage_->imageInsets);
    const auto titleArea = inset(content, storage_->titleInsets);
    imageSize.width = std::min(imageSize.width, imageArea.size.width);
    imageSize.height = std::min(imageSize.height, imageArea.size.height);
    const double titleWidth = std::min(title.width, std::max(0.0, titleArea.size.width - imageSize.width));
    result.image = {imageArea.origin.x, imageArea.origin.y, imageSize.width, imageSize.height};
    result.title = {titleArea.origin.x, titleArea.origin.y, titleWidth, title.height};
    if (horizontal == ButtonHorizontalAlignment::Fill) {
        const double naturalWidth = imageSize.width + titleWidth;
        if (naturalWidth > 0) {
            result.image.size.width *= imageArea.size.width / naturalWidth;
            result.title.size.width *= titleArea.size.width / naturalWidth;
        }
        result.title.origin.x += titleArea.size.width - result.title.size.width;
    } else if (horizontal == ButtonHorizontalAlignment::Left) {
        if (layoutsRightToLeft()) {
            result.image.origin.x += titleWidth;
        } else {
            result.title.origin.x += imageSize.width;
        }
    } else if (horizontal == ButtonHorizontalAlignment::Right) {
        result.image.origin.x +=
            std::max(0.0, imageArea.size.width - imageSize.width - (layoutsRightToLeft() ? 0 : titleWidth));
        result.title.origin.x +=
            titleArea.size.width - titleWidth - (layoutsRightToLeft() ? imageSize.width : 0);
    } else {
        result.image.origin.x += std::max(
            0.0,
            (imageArea.size.width - imageSize.width + (layoutsRightToLeft() ? titleWidth : -titleWidth)) / 2
        );
        result.title.origin.x += (titleArea.size.width - titleWidth +
                                  (layoutsRightToLeft() ? -imageSize.width : imageSize.width)) /
                                 2;
    }
    auto alignVertical = [&](lightmorph::Rect &rect, lightmorph::Rect area, bool clamp) {
        if (storage_->vertical == ButtonVerticalAlignment::Fill) {
            rect.size.height = area.size.height;
        } else if (storage_->vertical == ButtonVerticalAlignment::Bottom) {
            rect.origin.y += area.size.height - rect.size.height;
        } else if (storage_->vertical == ButtonVerticalAlignment::Center) {
            const auto offset = (area.size.height - rect.size.height) / 2;
            rect.origin.y += clamp ? std::max(0.0, offset) : offset;
        }
    };
    alignVertical(result.image, imageArea, true);
    alignVertical(result.title, titleArea, false);
    return result;
}

lightmorph::Rect Button::titleRectForContentRect(lightmorph::Rect content) const {
    return contentGeometry(content).title;
}

lightmorph::Rect Button::imageRectForContentRect(lightmorph::Rect content) const {
    return contentGeometry(content).image;
}

lightmorph::Size Button::sizeThatFits(lightmorph::Size) const {
    storage_->internalTitleInsets = {};
    const auto &config = storage_->configuration;
    const auto title = titleSize();
    const auto image = displayedImage();
    const auto imageSize = image ? image->size() : lightmorph::Size{};
    lightmorph::Size result;
    const auto measures = config ? this->measures() : Measures{};
    ButtonInsets insets = config ? measures.insets : storage_->contentInsets;
    if (config) {
        const auto subtitle = textSize(
            config->subtitle,
            scaledFontSize(measures.subtitleFontSize),
            measures.weight,
            traitCollection().displayScale
        );
        const lightmorph::Size text{
            std::max(title.width, subtitle.width),
            title.height + subtitle.height +
                (title.height > 0 && subtitle.height > 0 ? measures.titlePadding : 0)
        };
        const double gap = image && text.height > 0 ? config->imagePadding : 0;
        // A symbol is as tall as a line of its size, so that a button is as tall with it as with a title.
        double lineHeight = imageSize.height;
        const auto *symbol = image ? image->symbolConfiguration() : nullptr;
        if (symbol && traitCollection().userInterfaceIdiom != UserInterfaceIdiom::Mac) {
            const double scale = std::max(1.0, traitCollection().displayScale);
            const auto font = Font::systemFont(symbol->pointSize.value_or(scaledFontSize(measures.fontSize)));
            lineHeight = std::ceil(font.lineHeight() * scale) / scale;
        }
        const bool stacked = config->imagePlacement == ButtonImagePlacement::Top ||
                             config->imagePlacement == ButtonImagePlacement::Bottom;
        result = {
            stacked ? std::max(text.width, imageSize.width) : text.width + imageSize.width + gap,
            stacked ? text.height + imageSize.height + gap : std::max(text.height, lineHeight)
        };
        if (const auto indicator = indicatorImage()) {
            result.width += indicatorGap + indicator->size().width;
        }
    } else {
        result = {title.width + imageSize.width, std::max(title.height, imageSize.height)};
        if (!image && !currentBackgroundImage() && title.height > 0 && insets == ButtonInsets{}) {
            result.width = std::max(30.0, result.width);
            result.height += 12;
            storage_->internalTitleInsets = {6, 0, 6, 0};
        }
    }
    result.width = std::max(0.0, result.width + insets.left + insets.right);
    result.height = std::max(0.0, result.height + insets.top + insets.bottom);
    if (!config) {
        if (const auto background = currentBackgroundImage()) {
            result.width = std::max(result.width, background->size().width);
            result.height = std::max(result.height, background->size().height);
        }
    }
    return result;
}

void Button::layoutSubviews() {
    const auto lifetime = shared_from_this();
    if (storage_->configuration && storage_->needsLegacyContentUpdate) {
        storage_->needsLegacyContentUpdate = false;
        if (const auto title = titleForState(state())) {
            storage_->configuration->title = title;
        }
        if (const auto image = imageForState(state())) {
            storage_->configuration->image = image;
        }
    }
    if (storage_->needsConfigurationUpdate && storage_->configuration && !storage_->updatingConfiguration) {
        storage_->needsConfigurationUpdate = false;
        storage_->updatingConfiguration = true;
        try {
            updateConfiguration();
        } catch (...) {
            storage_->updatingConfiguration = false;
            storage_->needsConfigurationUpdate = true;
            throw;
        }
        storage_->updatingConfiguration = false;
    }
    ensureSubviews();
    const auto config = storage_->configuration;
    const auto content = contentRectForBounds(bounds());
    const auto geometry = contentGeometry(content);
    const auto titleRect = titleRectForContentRect(content);
    const auto imageRect = imageRectForContentRect(content);
    storage_->background->setFrame(backgroundRectForBounds(bounds()));
    storage_->backgroundImage->setFrame(backgroundRectForBounds(bounds()));
    storage_->backgroundImage->setImage(config ? nullptr : currentBackgroundImage());
    storage_->image->setFrame(imageRect);
    const auto indicator = indicatorImage();
    if (indicator && !storage_->indicator) {
        storage_->indicator = std::make_shared<ImageView>();
        storage_->title->superview()->addSubview(storage_->indicator);
    }
    const auto &indicatorView = storage_->indicator;
    if (indicatorView) {
        indicatorView->setHidden(!indicator);
        indicatorView->setFrame(geometry.indicator);
    }
    const auto previousTitle = labelContentImage(*storage_->title);
    const auto previousSubtitle = labelContentImage(*storage_->subtitle);
    const auto previousImage = storage_->image->image();
    const auto previousIndicator = indicatorView ? indicatorView->image() : nullptr;
    const double previousImageAlpha = storage_->image->alpha();
    const auto &traits = traitCollection();
    const auto previousBackground = storage_->displayedBackground;
    const bool updatesContent = storage_->dirtyText || storage_->titleRasterSize != titleRect.size ||
                                storage_->subtitleRasterSize != geometry.subtitle.size;
    const auto style = config ? displayedStyle() : ButtonConfiguration::Style::Plain;
    // Where a press fades the content, the image view fades as a whole.
    const bool fades = config && looksEnabled() && isHighlighted() && !isLifted() &&
                       storage_->automaticallyUpdates &&
                       (!isDark(traits) || style == ButtonConfiguration::Style::Filled);
    if (updatesContent) {
        auto imageColor = tintColor().components(traits);
        if (fades) {
            imageColor =
                config->foregroundColor.value_or(styleForegroundColor(style, tintColor())).components(traits);
        } else if (config) {
            imageColor = displayedTitleColor();
        } else if (!isEnabled()) {
            imageColor = systemDisabledColor().components(traits);
        }
        // An image view rendering with a monochromatic treatment draws the template itself, in its content
        // effect's tint.
        storage_->image->setImage(
            storage_->image->shouldRenderWithMonochromatic() ? displayedImage()
                                                             : storage_->tinted(displayedImage(), imageColor)
        );
        if (indicator) {
            indicatorView->setImage(
                indicatorView->shouldRenderWithMonochromatic() ? indicator
                                                               : indicator->withTintColor(Color(imageColor))
            );
        }
    }
    storage_->title->setFrame(titleRect);
    storage_->subtitle->setFrame(geometry.subtitle);
    const auto title = displayedTitle();
    const auto color = displayedTitleColor();
    const auto measures = config ? this->measures() : Measures{};
    if (storage_->dirtyText || storage_->titleRasterSize != titleRect.size) {
        updateTextLabel(
            *storage_->title,
            title,
            config && config->titleFont ? *config->titleFont
                                        : Font::systemFont(
                                              config ? scaledFontSize(measures.fontSize) : storage_->fontSize,
                                              config ? measures.weight : storage_->fontWeight
                                          ),
            color
        );
        storage_->titleRasterSize = titleRect.size;
    }
    if (storage_->dirtyText || storage_->subtitleRasterSize != geometry.subtitle.size) {
        updateTextLabel(
            *storage_->subtitle,
            config ? config->subtitle : std::nullopt,
            Font::systemFont(
                config ? scaledFontSize(measures.subtitleFontSize) : storage_->fontSize,
                config ? measures.weight : FontWeight::Regular
            ),
            color
        );
        storage_->subtitleRasterSize = geometry.subtitle.size;
    }
    storage_->dirtyText = false;
    updatePressFeedback();
    applyFeedbackAlpha();
    lightmorph::Color background{0, 0, 0, 0};
    if (config) {
        switch (style) {
            case ButtonConfiguration::Style::Plain:
            case ButtonConfiguration::Style::Glass:
            case ButtonConfiguration::Style::ClearGlass:
                break;
            case ButtonConfiguration::Style::Gray:
                background = Color::secondarySystemFill().components(traits);
                break;
            case ButtonConfiguration::Style::Tinted:
                background = tintColor().components(traits);
                background.alpha *= isDark(traits) ? .25f : .18f;
                break;
            case ButtonConfiguration::Style::Filled:
            case ButtonConfiguration::Style::ProminentGlass:
            case ButtonConfiguration::Style::ProminentClearGlass:
                background = tintColor().components(traits);
                break;
        }
        if (config->backgroundColor && !isLifted()) {
            background = config->backgroundColor->components(traits);
        }
        if (storage_->automaticallyUpdates) {
            const bool styled = style != ButtonConfiguration::Style::Plain && background.alpha > 0;
            if (!looksEnabled()) {
                if (glassStyle(style)) {
                    // The glass keeps a tint without color.
                    background = {.5f, .5f, .5f, styled ? .43f : 0};
                } else if (styled && !config->backgroundColor) {
                    background = Color::secondarySystemFill().components(traits);
                    background.alpha *= .75f;
                } else {
                    background.alpha *= .3f;
                }
            } else if (isHighlighted() && !glassStyle(style)) {
                // Adjust highlight background opacity or lighten tinted surfaces by appearance style.
                if (!isDark(traits)) {
                    background.alpha *= style == ButtonConfiguration::Style::Tinted ? .65f : .75f;
                } else if (style == ButtonConfiguration::Style::Tinted) {
                    background.alpha *= .7f;
                } else if (styled) {
                    background =
                        overlayingWhite(background, style == ButtonConfiguration::Style::Gray ? .05f : .2f);
                }
            }
        }
    }
    const double imageAlpha = fades && !glassStyle(style) ? .75 : 1;
    auto curve = std::exchange(storage_->tintCurve, {});
    if (config && updatesContent && storage_->hasDisplayedContent &&
        (storage_->animateConfiguration || curve)) {
        storage_->configurationCurve = std::move(curve);
        storage_->titleTransition.begin(previousTitle, labelContentImage(*storage_->title));
        storage_->subtitleTransition.begin(previousSubtitle, labelContentImage(*storage_->subtitle));
        storage_->imageTransition.begin(previousImage, storage_->image->image());
        if (indicatorView) {
            storage_->indicatorTransition.begin(previousIndicator, indicatorView->image());
            indicatorView->setImage(storage_->indicatorTransition.image(0));
            indicatorView->setAlpha(previousImageAlpha);
        }
        storage_->imageAlphaFrom = previousImageAlpha;
        storage_->imageAlphaTarget = imageAlpha;
        storage_->image->setAlpha(previousImageAlpha);
        storage_->backgroundFrom = previousBackground;
        storage_->backgroundTarget = background;
        storage_->configurationStart.reset();
        storage_->configurationAnimating = true;
        setLabelContentImage(*storage_->title, storage_->titleTransition.image(0));
        setLabelContentImage(*storage_->subtitle, storage_->subtitleTransition.image(0));
        storage_->image->setImage(storage_->imageTransition.image(0));
        setNeedsAnimationUpdate();
    } else if (updatesContent || !storage_->configurationAnimating) {
        storage_->configurationAnimating = false;
        storage_->titleTransition.clear();
        storage_->subtitleTransition.clear();
        storage_->imageTransition.clear();
        storage_->indicatorTransition.clear();
        displayBackground(background);
        if (config) {
            storage_->image->setAlpha(imageAlpha);
        }
        if (indicatorView) {
            indicatorView->setAlpha(imageAlpha);
        }
    }
    storage_->hasDisplayedContent = true;
    storage_->background->layer()->setCornerRadius(configuredCornerRadius());
    updateGlass();
}

double Button::configuredCornerRadius() const {
    if (!storage_->configuration) {
        return 0;
    }
    const auto &config = *storage_->configuration;
    double radius = ButtonConfiguration::capsule;
    if (config.cornerRadius) {
        radius = *config.cornerRadius;
    } else if (traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Mac) {
        radius = 6;
    } else if (!glassStyle(config.style)) {
        radius = FontMetrics().scaledValue(measures().cornerRadius, traitCollection());
    }
    // A container that has no size yet can leave the button a negative one.
    return std::max(0.0, std::min(radius, std::min(bounds().size.width, bounds().size.height) / 2));
}

void Button::updateGlass() {
    auto &s = *storage_;
    const auto style = s.configuration ? glassStyle(displayedStyle()) : std::nullopt;
    const auto move = [&](const std::shared_ptr<View> &destination) {
        for (const std::shared_ptr<View> view :
             {s.background,
              std::static_pointer_cast<View>(s.backgroundImage),
              std::static_pointer_cast<View>(s.image),
              std::static_pointer_cast<View>(s.indicator),
              std::static_pointer_cast<View>(s.title),
              std::static_pointer_cast<View>(s.subtitle)}) {
            if (view) {
                destination->addSubview(view);
            }
        }
    };
    if (!style) {
        if (s.glass) {
            move(shared_from_this());
            s.glass->removeFromSuperview();
            s.glass.reset();
            removeInteraction(s.flex);
            s.flex.reset();
            layer()->setCornerRadius(0);
        }
        return;
    }
    if (!s.glass) {
        s.glass = std::make_shared<VisualEffectView>(nullptr);
        s.glass->setUserInteractionEnabled(false);
        insertSubview(s.glass, 0);
        move(s.glass->contentView());
        // On the button, which has the touches, so that all of it follows them.
        s.flex = std::make_shared<FlexInteraction>();
        addInteraction(s.flex);
    }
    std::shared_ptr<GlassEffect> effect;
    if (!s.glassHidden) {
        effect = GlassEffect::effectWithStyle(*style);
        if (s.displayedBackground.alpha > 0) {
            effect->setTintColor(Color(s.displayedBackground));
        }
    }
    s.glass->setEffect(effect);
    s.flex->setLiftEnabled(isEnabled());
    s.flex->setFlexEnabled(isEnabled());
    s.flex->setGlowEnabled(isEnabled() && !s.glassHidden);
    // The glow takes the shape of the button's layer.
    layer()->setCornerRadius(configuredCornerRadius());
    layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    s.glass->setContinuousCornerRadius(configuredCornerRadius());
    s.glass->setFrame(bounds());
}

void Button::setGlassHidden(bool hidden) {
    storage_->glassHidden = hidden;
    updateGlass();
}

void Button::displayBackground(const lightmorph::Color &color) {
    storage_->displayedBackground = color;
    storage_->background->setBackgroundColor(storage_->glass ? Color::clear() : Color(color));
    if (storage_->glass) {
        updateGlass();
    }
}

std::shared_ptr<VisualEffectView> Button::glassView() const {
    return storage_->glass;
}

void Button::traitCollectionDidChange(const TraitCollection &previous) {
    Control::traitCollectionDidChange(previous);
    if (previous.hasDifferentColorAppearance(traitCollection())) {
        // Colors follow the new appearance immediately on trait changes.
        storage_->animateConfiguration = false;
        storage_->configurationAnimating = false;
        invalidateContent();
    } else if (
        previous.layoutDirection != traitCollection().layoutDirection ||
        previous.displayScale != traitCollection().displayScale ||
        previous.preferredContentSizeCategory != traitCollection().preferredContentSizeCategory
    ) {
        // Title sizes are rounded to the display's pixels.
        invalidateContent();
    }
}

void Button::stateDidChange() {
    Control::stateDidChange();
    if (!isEnabled() && menu_) {
        dismissMenu();
    }
    updatePressFeedback();
    storage_->needsLegacyContentUpdate = true;
    invalidateContent();
    storage_->needsConfigurationUpdate = true;
}

void Button::touchesBegan(const Touches &touches, const Event &event) {
    if (!isTracking()) {
        storage_->touchHasHighlighted = false;
    }
    Control::touchesBegan(touches, event);
}

// Another view's single-finger single tap never begins over the button; every other recognizer, pans and
// navigation swipes included, may.
bool Button::gestureRecognizerShouldBegin(const GestureRecognizer &gestureRecognizer) {
    if (gestureRecognizer.view().get() == this || !gestureRecognizer.isGestureType(GestureType::Tap)) {
        return true;
    }
    const auto *tap = dynamic_cast<const TapGestureRecognizer *>(&gestureRecognizer);
    return !tap || tap->numberOfTouchesRequired() != 1 || tap->numberOfTapsRequired() != 1;
}

void Button::applyFeedbackAlpha() {
    if (!storage_->title) {
        return;
    }
    storage_->title->setAlpha(storage_->feedbackAlpha);
    storage_->subtitle->setAlpha(storage_->feedbackAlpha);
    if (!storage_->configuration) {
        storage_->image->setAlpha(storage_->feedbackAlpha);
    }
}

void Button::updatePressFeedback() {
    auto &s = *storage_;
    if (s.configuration || s.type != ButtonType::System) {
        s.feedbackAlpha = 1;
        s.feedbackTarget = 1;
        s.feedbackAnimating = false;
        s.feedbackStart.reset();
        applyFeedbackAlpha();
        return;
    }
    // Exclude the selected+highlighted title and image from pressedness updates.
    if (isSelected() && isHighlighted()) {
        s.touchHasHighlighted = true;
        return;
    }
    // The highlighted alpha is 0.2 of the base in the light appearance and 0.4 in the dark one.
    const bool dark = traitCollection().userInterfaceStyle == UserInterfaceStyle::Dark;
    const double target = isHighlighted() ? (dark ? .4 : .2) : 1;
    if (target == s.feedbackTarget) {
        return;
    }
    s.feedbackFrom = s.feedbackAlpha;
    s.feedbackTarget = target;
    s.feedbackStart.reset();
    if (isHighlighted() && !s.touchHasHighlighted) {
        s.feedbackAlpha = target;
        s.feedbackAnimating = false;
    } else {
        s.feedbackAnimating = s.feedbackFrom != target;
        if (s.feedbackAnimating) {
            setNeedsAnimationUpdate();
        }
    }
    s.touchHasHighlighted |= isHighlighted();
    applyFeedbackAlpha();
}

bool Button::advanceAnimations(double timestamp) {
    auto &s = *storage_;
    if (!std::isfinite(timestamp)) {
        return s.feedbackAnimating || s.configurationAnimating;
    }
    if (s.feedbackAnimating) {
        if (!s.feedbackStart) {
            s.feedbackStart = timestamp;
        }
        const double fraction = std::clamp((timestamp - *s.feedbackStart) / .47, 0.0, 1.0);
        s.feedbackAlpha =
            std::lerp(s.feedbackFrom, s.feedbackTarget, detail::button::feedbackProgress(fraction));
        s.feedbackAnimating = fraction < 1;
        applyFeedbackAlpha();
    }
    if (s.configurationAnimating) {
        if (!s.configurationStart) {
            s.configurationStart = timestamp;
        }
        const double elapsed = timestamp - *s.configurationStart;
        const double fraction =
            std::clamp(s.configurationCurve ? s.configurationCurve(elapsed) : elapsed / .25, 0.0, 1.0);
        const double progress =
            s.configurationCurve ? fraction : ViewAnimation::progress(AnimationCurve::EaseInOut, fraction);
        setLabelContentImage(*s.title, s.titleTransition.image(progress));
        setLabelContentImage(*s.subtitle, s.subtitleTransition.image(progress));
        s.image->setImage(s.imageTransition.image(progress));
        s.image->setAlpha(std::lerp(s.imageAlphaFrom, s.imageAlphaTarget, progress));
        if (s.indicator) {
            s.indicator->setImage(s.indicatorTransition.image(progress));
            s.indicator->setAlpha(s.image->alpha());
        }
        const auto from = s.backgroundFrom;
        const auto to = s.backgroundTarget;
        displayBackground(
            {static_cast<float>(std::lerp(from.red, to.red, progress)),
             static_cast<float>(std::lerp(from.green, to.green, progress)),
             static_cast<float>(std::lerp(from.blue, to.blue, progress)),
             static_cast<float>(std::lerp(from.alpha, to.alpha, progress))}
        );
        s.configurationAnimating = fraction < 1;
        if (!s.configurationAnimating) {
            s.titleTransition.clear();
            s.subtitleTransition.clear();
            s.imageTransition.clear();
            s.indicatorTransition.clear();
        }
    }
    return s.feedbackAnimating || s.configurationAnimating;
}

bool Button::pointMostlyInside(lightmorph::Point point, const Event *event) const {
    const auto touch = event ? event->firstTouchForView(*this) : nullptr;
    if (touch && touch->type() == PointerKind::Mouse && BehaviorSettings::isDesktopInteractionEnabled()) {
        return pointInside(point);
    }
    return Control::pointMostlyInside(point, event);
}

void Button::sendActionsForEvents(ControlEvent events, const Event *event) {
    const auto lifetime = shared_from_this();
    if (primaryMenu_ && menu_ &&
        (includes(events, ControlEvent::TouchUpInside) ||
         includes(events, ControlEvent::PrimaryActionTriggered))) {
        showMenu();
        return;
    }
    if (storage_->toggles && includes(controlEventsForActionTriggered(), events)) {
        setSelected(!isSelected());
    }
    storage_->animateConfiguration =
        includes(events, ControlEvent::TouchDragInside) || includes(events, ControlEvent::TouchDragOutside) ||
        includes(events, ControlEvent::TouchDragEnter) || includes(events, ControlEvent::TouchDragExit) ||
        includes(events, ControlEvent::TouchUpInside) || includes(events, ControlEvent::TouchCancel) ||
        includes(events, ControlEvent::PrimaryActionTriggered);
    Control::sendActionsForEvents(events, event);
}

void Button::setContentEdgeInsets(ButtonInsets value) {
    validate(value);
    if (value == storage_->contentInsets) {
        return;
    }
    storage_->contentInsets = value;
    invalidateContent();
}

ButtonInsets Button::contentEdgeInsets() const {
    return storage_->contentInsets;
}

void Button::setTitleEdgeInsets(ButtonInsets value) {
    validate(value);
    if (value == storage_->titleInsets) {
        return;
    }
    storage_->titleInsets = value;
    invalidateContent();
}

ButtonInsets Button::titleEdgeInsets() const {
    return storage_->titleInsets;
}

void Button::setImageEdgeInsets(ButtonInsets value) {
    validate(value);
    if (value == storage_->imageInsets) {
        return;
    }
    storage_->imageInsets = value;
    invalidateContent();
}

ButtonInsets Button::imageEdgeInsets() const {
    return storage_->imageInsets;
}

void Button::setContentHorizontalAlignment(ButtonHorizontalAlignment value) {
    storage_->horizontal = value;
    invalidateContent();
}

ButtonHorizontalAlignment Button::contentHorizontalAlignment() const {
    return storage_->horizontal;
}

void Button::setContentVerticalAlignment(ButtonVerticalAlignment value) {
    storage_->vertical = value;
    invalidateContent();
}

ButtonVerticalAlignment Button::contentVerticalAlignment() const {
    return storage_->vertical;
}

void Button::setSemanticContentAttribute(SemanticContentAttribute attribute) {
    const auto previous = effectiveUserInterfaceLayoutDirection();
    Control::setSemanticContentAttribute(attribute);
    if (effectiveUserInterfaceLayoutDirection() != previous) {
        invalidateContent();
    }
}

// The content draws in the inherited tint.
void Button::tintColorDidChange() {
    Control::tintColorDidChange();
    storage_->tintCurve = detail::ViewAnimationState::currentAnimationCurve();
    invalidateContent();
}

void Button::setChangesSelectionAsPrimaryAction(bool value) {
    storage_->toggles = value;
    updateMenuSelection();
    invalidateContent();
}

bool Button::changesSelectionAsPrimaryAction() const {
    return storage_->toggles;
}

void Button::setAutomaticallyUpdatesConfiguration(bool value) {
    storage_->automaticallyUpdates = value;
    invalidateContent();
}

bool Button::automaticallyUpdatesConfiguration() const {
    return storage_->automaticallyUpdates;
}

double Button::titleFontSize() const {
    return storage_->fontSize;
}

void Button::setTitleFontWeight(FontWeight weight) {
    storage_->fontWeight = weight;
    invalidateContent();
}

FontWeight Button::titleFontWeight() const {
    return storage_->fontWeight;
}

lightmorph::Size Button::titleSize() const {
    const auto &config = storage_->configuration;
    return textSize(
        displayedTitle(),
        config ? scaledFontSize(measures().fontSize) : storage_->fontSize,
        config ? measures().weight : storage_->fontWeight,
        traitCollection().displayScale,
        storage_->title ? storage_->title->numberOfLines() : 1,
        config ? config->titleFont : std::nullopt
    );
}

const Button::PointerStyleProvider &Button::pointerStyleProvider() const {
    return storage_->pointerStyleProvider;
}

void Button::setPointerStyleProvider(PointerStyleProvider provider) {
    storage_->pointerStyleProvider = std::move(provider);
    if (storage_->pointerStyleProvider) {
        setPointerInteractionEnabled(true);
    }
    invalidatePointerInteraction();
}

std::shared_ptr<PointerRegion> Button::pointerInteractionRegionForRequest(
    PointerInteraction &interaction,
    const PointerRegionRequest &,
    const std::shared_ptr<PointerRegion> &defaultRegion
) {
    if (&interaction != existingPointerInteraction().get()) {
        return nullptr;
    }
    if (isSelected()) {
        return defaultRegion;
    }
    return PointerRegion::regionWithRect(defaultRegion->rect(), "morphglass.button.selectedRegion");
}

std::optional<PointerStyle> Button::pointerInteractionStyleForRegion(
    PointerInteraction &interaction, const std::shared_ptr<PointerRegion> &region
) {
    if (&interaction != existingPointerInteraction().get()) {
        return std::nullopt;
    }
    // Control hover styles are not modeled, so the button supplies its own proposed effect and shape.
    const auto effect = pointerEffect();
    const auto shape = shapeInContainer(superview());
    if (storage_->pointerStyleProvider) {
        return storage_->pointerStyleProvider(*this, effect, shape);
    }
    return PointerStyle::styleWithEffect(effect, shape);
}

PreviewParameters Button::pointerEffectPreviewParameters() {
    PreviewParameters parameters;
    if (const auto &config = storage_->configuration) {
        if (displayedStyle() != ButtonConfiguration::Style::Plain || config->backgroundColor) {
            parameters.shadowPath = lightmorph::Path::roundedRectangle(bounds(), configuredCornerRadius());
        }
        return parameters;
    }
    if (buttonType() == ButtonType::Close) {
        parameters.shadowPath = lightmorph::Path::ellipse(bounds());
    }
    // A separate selection indicator bounds override is not modeled for selected buttons.
    return parameters;
}

std::shared_ptr<PointerEffect> Button::pointerEffectWithPreview(TargetedPreview preview) {
    if (const auto &config = storage_->configuration) {
        if (displayedStyle() != ButtonConfiguration::Style::Plain || config->backgroundColor) {
            return PointerLiftEffect::effectWithPreview(std::move(preview));
        }
        return PointerEffect::effectWithPreview(std::move(preview));
    }
    if (buttonType() == ButtonType::Close) {
        return PointerLiftEffect::effectWithPreview(std::move(preview));
    }
    if (buttonType() == ButtonType::Custom && backgroundColor().components(traitCollection()).alpha >= 1) {
        return PointerLiftEffect::effectWithPreview(std::move(preview));
    }
    return PointerEffect::effectWithPreview(std::move(preview));
}

std::shared_ptr<PointerEffect> Button::pointerEffect() {
    const auto self = std::static_pointer_cast<Button>(shared_from_this());
    return pointerEffectWithPreview(TargetedPreview(self, pointerEffectPreviewParameters()));
}

std::optional<PointerShape> Button::shapeInContainer(const std::shared_ptr<View> &container) {
    if (!container) {
        return std::nullopt;
    }
    double radius = -1;
    if (const auto &config = storage_->configuration) {
        if (displayedStyle() != ButtonConfiguration::Style::Plain || config->backgroundColor) {
            radius = configuredCornerRadius();
        }
    } else if (layer()->cornerRadius() > 0) {
        radius = layer()->cornerRadius();
    }
    const auto rect = bounds();
    const auto origin = convertPointToView(rect.origin, container);
    if (!origin) {
        return std::nullopt;
    }
    const lightmorph::Rect converted{origin->x, origin->y, rect.size.width, rect.size.height};
    return radius >= 0 ? PointerShape::shapeWithRoundedRect(converted, radius)
                       : PointerShape::shapeWithRoundedRect(converted);
}

void Button::focusDidChange(bool focused) {
    Control::focusDidChange(focused);
    if (traitCollection().userInterfaceIdiom == UserInterfaceIdiom::TV) {
        storage_->animateConfiguration = false;
        invalidateContent();
    }
}

std::optional<FocusEffect> Button::focusEffect() const {
    // What has a name beside it is all that there is to press in its row.
    auto owner = superview();
    if (std::dynamic_pointer_cast<Picker>(owner)) {
        owner = owner->superview();
    }
    if (std::dynamic_pointer_cast<LabeledContent>(owner)) {
        if (const auto row = detail::rowFocusEffect(*this)) {
            return row;
        }
    }
    const auto size = bounds().size;
    return FocusEffect{{0, 0, size.width, size.height}, configuration() ? configuredCornerRadius() : 6};
}

std::string Button::defaultAccessibilityLabel() const {
    if (const auto title = displayedTitle(); title && !title->empty()) {
        return *title;
    }
    auto label = Control::defaultAccessibilityLabel();
    if (label.empty()) {
        const auto &configuration = storage_->configuration;
        const auto image = configuration && configuration->image ? configuration->image : currentImage();
        label = image ? image->accessibilityLabel() : std::string();
    }
    return label;
}

std::string Button::defaultAccessibilityValue() const {
    if (hasAny(accessibilityRole(), AccessibilityTraits::ToggleButton)) {
        return isSelected() ? "1" : "0";
    }
    const auto &configuration = storage_->configuration;
    return configuration ? configuration->subtitle.value_or(std::string()) : std::string();
}

AccessibilityTraits Button::accessibilityRole() const {
    const bool toggles = changesSelectionAsPrimaryAction() && !menu_;
    return toggles ? AccessibilityTraits::Button | AccessibilityTraits::ToggleButton
                   : AccessibilityTraits::Button;
}

} // namespace morphglass
