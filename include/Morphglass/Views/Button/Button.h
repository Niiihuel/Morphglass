//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Text/Font/Font.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include <map>

namespace morphglass {
class Menu;
enum class MenuElementOrder;
class Action;
class VisualEffectView;

// Visual and behavioral style of a button. Custom and System build their respective appearances; Close
// enables its pointer interaction and otherwise draws as a custom button (no built-in close glyph).
enum class ButtonType { Custom, System, Close };
enum class ButtonHorizontalAlignment { Center, Left, Right, Fill, Leading, Trailing };
enum class ButtonVerticalAlignment { Center, Top, Bottom, Fill };
enum class ButtonImagePlacement { Top, Leading, Bottom, Trailing };
// How a button's title and subtitle align with each other.
enum class ButtonTitleAlignment { Automatic, Leading, Center, Trailing };

struct ButtonInsets {
    double top = 0;
    double left = 0;
    double bottom = 0;
    double right = 0;
    bool operator==(const ButtonInsets &) const = default;
};

// Configuration insets are directional: left/right mean leading/trailing here.
struct ButtonConfiguration {
    // The glass styles lay the content on a glass that follows the touch: Regular or Clear, and with the tint
    // color when prominent.
    enum class Style { Plain, Gray, Tinted, Filled, Glass, ProminentGlass, ClearGlass, ProminentClearGlass };
    enum class Size { Mini, Small, Medium, Large };
    // The chevrons after the title of a button that opens a menu. By itself, one whose title is the menu's
    // choice has them.
    enum class Indicator { Automatic, None, Popup };
    // A corner radius that rounds the button to half its height.
    static constexpr double capsule = 1e4;

    // A capsule of the style, which must be one of glass.
    static ButtonConfiguration glass(Style style = Style::Glass) {
        ButtonConfiguration configuration;
        configuration.style = style;
        configuration.cornerRadius = capsule;
        return configuration;
    }

    // Sets the insets, the font and the corners to those of the size.
    void setButtonSize(Size size);

    Style style = Style::Plain;
    std::optional<std::string> title;
    std::optional<std::string> subtitle;
    std::shared_ptr<const Image> image;
    ButtonInsets contentInsets{7, 12, 7, 12};
    ButtonImagePlacement imagePlacement = ButtonImagePlacement::Leading;
    double imagePadding = 0;
    double titlePadding = 0;
    ButtonTitleAlignment titleAlignment = ButtonTitleAlignment::Automatic;
    Indicator indicator = Indicator::Automatic;
    // For the Large content size category: they follow that of the traits, and a title font does not.
    double fontSize = 17;
    double subtitleFontSize = 13;
    // By default a capsule as tall as one line, which keeps its corners when it is taller, one of any height
    // in glass, and nearly square corners on the Mac.
    std::optional<double> cornerRadius;
    std::optional<Color> foregroundColor;
    std::optional<Color> backgroundColor;
    std::optional<Font> titleFont;
    Size buttonSize = Size::Medium;
};

// Interactive button control with per-state content resolution and explicit view-owned composition.
class Button : public Control {
    public:
    using ConfigurationUpdateHandler = std::function<void(std::shared_ptr<Button>)>;

    // Callback returning the pointer style for the button from its proposed effect and shape.
    using PointerStyleProvider = std::function<std::optional<PointerStyle>(
        Button &button,
        std::shared_ptr<PointerEffect> proposedEffect,
        std::optional<PointerShape> proposedShape
    )>;

    explicit Button(ButtonType type = ButtonType::Custom);

    ~Button() override;

    ButtonType buttonType() const;

    void setTitle(std::optional<std::string> title, ControlState state = ControlState::Normal);

    std::optional<std::string> titleForState(ControlState state) const;

    std::optional<std::string> currentTitle() const;

    void setTitleColor(std::optional<Color> color, ControlState state = ControlState::Normal);

    std::optional<Color> titleColorForState(ControlState state) const;

    Color currentTitleColor() const;

    void setImage(std::shared_ptr<const Image> image, ControlState state = ControlState::Normal);

    std::shared_ptr<const Image> imageForState(ControlState state) const;

    std::shared_ptr<const Image> currentImage() const;

    void setBackgroundImage(std::shared_ptr<const Image> image, ControlState state = ControlState::Normal);

    std::shared_ptr<const Image> backgroundImageForState(ControlState state) const;

    std::shared_ptr<const Image> currentBackgroundImage() const;

    void setContentEdgeInsets(ButtonInsets insets);

    ButtonInsets contentEdgeInsets() const;

    void setTitleEdgeInsets(ButtonInsets insets);

    ButtonInsets titleEdgeInsets() const;

    void setImageEdgeInsets(ButtonInsets insets);

    ButtonInsets imageEdgeInsets() const;

    void setContentHorizontalAlignment(ButtonHorizontalAlignment alignment);

    ButtonHorizontalAlignment contentHorizontalAlignment() const;

    void setContentVerticalAlignment(ButtonVerticalAlignment alignment);

    ButtonVerticalAlignment contentVerticalAlignment() const;

    // The image and title swap sides.
    void setSemanticContentAttribute(SemanticContentAttribute attribute) override;

    void setTitleFontSize(double size);

    double titleFontSize() const;

    void setTitleFontWeight(FontWeight weight);

    FontWeight titleFontWeight() const;

    void setChangesSelectionAsPrimaryAction(bool enabled);

    bool changesSelectionAsPrimaryAction() const;

    // A secondary menu opens on a long press. A primary menu opens on a tap and, with
    // changesSelectionAsPrimaryAction, mirrors its selected action as a pop-up button.
    void setMenu(std::shared_ptr<Menu> menu);

    std::shared_ptr<Menu> menu() const {
        return menu_;
    }

    // The menu whose keyboard shortcuts work while it is closed.
    virtual std::shared_ptr<Menu> menuForShortcuts() const {
        return menu_;
    }

    // How the menu lists its elements when it opens upwards.
    MenuElementOrder preferredMenuElementOrder() const;

    void setPreferredMenuElementOrder(MenuElementOrder order);

    void setShowsMenuAsPrimaryAction(bool shows);

    bool showsMenuAsPrimaryAction() const {
        return primaryMenu_;
    }

    bool showMenu();

    void dismissMenu();

    // Whether its menu is open.
    bool isMenuPresented() const;

    void didMoveFromWindow(
        const std::shared_ptr<View> &fromWindow, const std::shared_ptr<View> &toWindow
    ) override;

    void setConfiguration(std::optional<ButtonConfiguration> configuration);

    std::optional<ButtonConfiguration> configuration() const;

    void setConfigurationUpdateHandler(ConfigurationUpdateHandler handler);

    void setAutomaticallyUpdatesConfiguration(bool enabled);

    bool automaticallyUpdatesConfiguration() const;

    void setNeedsUpdateConfiguration();

    virtual void updateConfiguration();

    std::shared_ptr<ImageView> imageView();

    // The labels showing the title and the configuration's subtitle (titleLabel, subtitleLabel).
    std::shared_ptr<Label> titleLabel();

    std::shared_ptr<Label> subtitleLabel();

    virtual lightmorph::Rect backgroundRectForBounds(lightmorph::Rect bounds) const;

    virtual lightmorph::Rect contentRectForBounds(lightmorph::Rect bounds) const;

    virtual lightmorph::Rect titleRectForContentRect(lightmorph::Rect content) const;

    virtual lightmorph::Rect imageRectForContentRect(lightmorph::Rect content) const;

    lightmorph::Size sizeThatFits(lightmorph::Size availableSize) const override;

    // Shows the menu, if that is what a tap does.
    void performPress() override;

    std::optional<FocusEffect> focusEffect() const override;

    void focusDidChange(bool focused) override;

    void touchesBegan(const Touches &touches, const Event &event) override;

    ControlEvent controlEventsForActionTriggered() const override {
        return ControlEvent::TouchUpInside;
    }

    // Follows Control's rule, except that a mouse with desktop interaction enabled is inside only over
    // the button.
    bool pointMostlyInside(lightmorph::Point point, const Event *event) const override;

    bool gestureRecognizerShouldBegin(const GestureRecognizer &gestureRecognizer) override;

    const PointerStyleProvider &pointerStyleProvider() const;

    // A provider enables the pointer interaction; any change invalidates it.
    void setPointerStyleProvider(PointerStyleProvider provider);

    // For the button's pointer interaction, returns the default region while selected and a distinct
    // region over the default region's rectangle otherwise, so a selection change enters a new region.
    std::shared_ptr<PointerRegion> pointerInteractionRegionForRequest(
        PointerInteraction &interaction,
        const PointerRegionRequest &request,
        const std::shared_ptr<PointerRegion> &defaultRegion
    ) override;

    std::optional<PointerStyle> pointerInteractionStyleForRegion(
        PointerInteraction &interaction, const std::shared_ptr<PointerRegion> &region
    ) override;

    bool stopsVisualEffectSubviewTintPropagation() const override {
        return true;
    }

    protected:
    std::string defaultAccessibilityLabel() const override;

    std::string defaultAccessibilityValue() const override;

    AccessibilityTraits accessibilityRole() const override;

    bool advanceAnimations(double timestamp) override;

    void layoutSubviews() override;

    void stateDidChange() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    void tintColorDidChange() override;

    // A toggle button updates its selection when the events include one of
    // controlEventsForActionTriggered, notifies its visual provider of the events, and then delegates
    // delivery to Control.
    void sendActionsForEvents(ControlEvent events, const Event *event) override;

    // Lays out and draws the title and image again at the next layout.
    void invalidateContent();

    // The visual provider's effect. With a configuration a lift effect when the configuration's background
    // obscures the content (a gray, tinted or filled style), else the automatic effect; without one a lift
    // effect for a system-provided or custom button with an opaque background color, else the automatic
    // effect.
    virtual std::shared_ptr<PointerEffect> pointerEffectWithPreview(TargetedPreview preview);

    virtual PreviewParameters pointerEffectPreviewParameters();

    // PointerEffectWithPreview of a preview of the button with pointerEffectPreviewParameters.
    std::shared_ptr<PointerEffect> pointerEffect();

    // The visual provider's pointer shape in `container`'s coordinates: the button's visual bounds as a
    // rounded rectangle with their corner radius, or with the default radius when the radius is negative.
    // Morphglass's visual bounds are the button's bounds with the configuration's corner radius (or none).
    std::optional<PointerShape> shapeInContainer(const std::shared_ptr<View> &container);

    private:
    // The configuration's corner radius, at most half the button's shorter side.
    double configuredCornerRadius() const;

    double scaledFontSize(double size) const;

    // The glass of a glass style, once it is laid out.
    std::shared_ptr<VisualEffectView> glassView() const;

    // Lays the content on glass while the configuration has a glass style.
    void updateGlass();

    // Whether the menu has the button's glass.
    void setGlassHidden(bool hidden);

    // The color of the background: of its glass, when it has one.
    void displayBackground(const lightmorph::Color &color);

    // Whether the content lays out right to left: the effective layout direction.
    bool layoutsRightToLeft() const {
        return effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    }

    void ensureSubviews();

    void updatePressFeedback();

    void applyFeedbackAlpha();

    void updateMenuSelection();

    std::optional<std::string> displayedTitle() const;

    std::shared_ptr<const Image> displayedImage() const;

    // The style of the configuration, which must exist, or the one that marks it as selected.
    ButtonConfiguration::Style displayedStyle() const;

    lightmorph::Color displayedTitleColor() const;

    // Whether a configured button is drawn as enabled, which it is not while its tint is dimmed.
    bool looksEnabled() const;

    struct Content;
    struct Geometry;

    struct Measures;

    // Those of the configuration, which there must be.
    Measures measures() const;

    // Whether a television shows it with the focus.
    bool isLifted() const;
    struct Storage;
    Geometry contentGeometry(lightmorph::Rect content) const;

    // Null without one.
    std::shared_ptr<const Image> indicatorImage() const;

    lightmorph::Size titleSize() const;

    std::unique_ptr<Storage> storage_;
    class MenuPresentation;
    std::shared_ptr<MenuPresentation> menuPresentation_;
    std::shared_ptr<Menu> menu_;
    std::shared_ptr<morphglass::Action> menuSelection_;
    MenuElementOrder menuOrder_{};
    bool primaryMenu_ = false;
};
} // namespace morphglass
