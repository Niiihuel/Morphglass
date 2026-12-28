//
//  ControlTile.cpp
//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/ControlTile/ControlTile.h"
#include "Morphglass/Animation/Animation.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Interactions/FlexInteraction/FlexInteraction.h"
#include "Morphglass/Views/GradientView/GradientView.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include <algorithm>
#include <utility>

namespace morphglass {
namespace {
// Measured on the Control Center of macOS 26.
constexpr double tileSide = 64;
constexpr double discSide = 36;
constexpr double inset = 14;
constexpr double textSpacing = 6;
constexpr double linePitch = 16.25;
// Of the middle of the text beneath the disc's.
constexpr double lineOffset = 0.6;
constexpr double arrowTrailing = 16;
// The end of the text, that the arrow fades.
constexpr double fadeLength = 32;
constexpr double largeCornerRadius = 32;
constexpr double titleSize = 12;
constexpr double subtitleSize = 11;
constexpr double symbolSize = 17;
// Without a disc.
constexpr double plainSymbolSize = 20;
constexpr float discAlpha = 0.25F;
// The shade of the Control Center of macOS 26, for a tile without glass.
constexpr float shadeAlpha = 0.72F;
constexpr float hoveredShadeAlpha = 0.63F;
constexpr float hoveredAlpha = 0.035F;

constexpr float subtitleAlpha = 0.65F;
constexpr float disabledAlpha = 0.4F;
constexpr double changeDuration = 0.3;
constexpr double hoverDuration = 0.15;
} // namespace

namespace detail::controlTile {
// The symbol, on what is filled while the tile is on. It is a control of its own beside the tile's details.
class Disc final : public Control {
    public:
    explicit Disc(ControlTile &tile) : tile_(tile) {
        image_->setUserInteractionEnabled(false);
        layer()->setName("ControlTileDisc");
    }

    void install() {
        addSubview(image_);
    }

    void setSymbol(const std::string &symbol, bool animated) {
        const auto image = Image::systemNamed(
            symbol,
            ImageSymbolConfiguration::withPointSize(
                tile_.tileSize() == ControlTileSize::Small ? plainSymbolSize : symbolSize
            )
        );
        if (image && animated) {
            image_->setSymbolImage(image, SymbolReplaceTransition::DownUp, {.speed = 1.6});
        } else {
            image_->setImage(image);
        }
        setNeedsLayout();
    }

    void setColors(const Color &fill, const Color &symbol) {
        setBackgroundColor(fill);
        image_->setTintColor(symbol);
    }

    bool canBecomeFocused() const override {
        return isUserInteractionEnabled() && Control::canBecomeFocused();
    }

    protected:
    std::string defaultAccessibilityLabel() const override {
        return tile_.title();
    }

    std::string defaultAccessibilityValue() const override {
        return tile_.isToggle() ? (tile_.isOn() ? "1" : "0") : std::string();
    }

    AccessibilityTraits accessibilityRole() const override {
        return tile_.isToggle() ? AccessibilityTraits::ToggleButton : AccessibilityTraits::Button;
    }

    void layoutSubviews() override {
        const auto size = bounds().size;
        layer()->setCornerRadius(std::min(size.width, size.height) / 2);
        const auto fitting = image_->sizeThatFits(size);
        image_->setBounds({0, 0, fitting.width, fitting.height});
        image_->setCenter({size.width / 2, size.height / 2});
    }

    void sendActionsForEvents(ControlEvent events, const Event *event) override {
        if (events == ControlEvent::TouchUpInside) {
            tile_.press(event);
        }
    }

    private:
    // It is in the tile.
    ControlTile &tile_;
    std::shared_ptr<ImageView> image_ = std::make_shared<ImageView>();
};
} // namespace detail::controlTile

std::shared_ptr<ControlTile>
ControlTile::create(std::string symbol, std::string title, ControlTileSize size) {
    const auto tile = std::make_shared<ControlTile>();
    tile->symbol_ = std::move(symbol);
    tile->title_ = std::move(title);
    tile->size_ = size;
    tile->install();
    return tile;
}

void ControlTile::install() {
    disc_ = std::make_shared<detail::controlTile::Disc>(*this);
    disc_->install();
    disc_->setSymbol(symbol_, false);
    titleLabel_ = std::make_shared<Label>();
    titleLabel_->setFont(Font::systemFont(titleSize, FontWeight::Semibold));
    titleLabel_->setText(title_);
    subtitleLabel_ = std::make_shared<Label>();
    subtitleLabel_->setFont(Font::systemFont(subtitleSize));
    subtitleLabel_->setTextColor(Color::label().withAlphaComponent(subtitleAlpha));
    texts_ = std::make_shared<View>();
    texts_->layer()->setName("ControlTileText");
    texts_->addSubview(titleLabel_);
    texts_->addSubview(subtitleLabel_);
    fade_ = GradientView::create(Gradient::linear(Gradient::evenly({Color::black(), Color::black()})));
    arrow_ = std::make_shared<ImageView>(Image::systemNamed(
        "chevron.forward", ImageSymbolConfiguration::withPointSize(subtitleSize, ImageSymbolWeight::Medium)
    ));
    arrow_->setTintColor(Color::tertiaryLabel());
    arrow_->setAlpha(0);
    arrow_->layer()->setName("ControlTileArrow");
    surface_ = std::make_shared<View>();
    surface_->layer()->setName("ControlTileSurface");
    surface_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    const auto hover = std::make_shared<HoverGestureRecognizer>();
    hover->addTarget(std::static_pointer_cast<ControlTile>(shared_from_this()), &ControlTile::hovered);
    addGestureRecognizer(hover);
    // On the tile, so that all of it follows the finger.
    flex_ = std::make_shared<FlexInteraction>();
    addInteraction(flex_);
    layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    installGlass(std::nullopt);
    update();
}

void ControlTile::installGlass(std::optional<std::string> backdropGroupName) {
    if (glass_) {
        glass_->removeFromSuperview();
    }
    glass_ = std::make_shared<VisualEffectView>(
        showsGlass_ ? GlassEffect::effectWithStyle(GlassEffectStyle::Regular) : nullptr,
        std::move(backdropGroupName)
    );
    addSubview(glass_);
    for (const std::shared_ptr<View> &part :
         std::initializer_list<std::shared_ptr<View>>{surface_, disc_, texts_, arrow_}) {
        glass_->contentView()->addSubview(part);
    }
    setNeedsLayout();
}

void ControlTile::setBackdropGroupName(std::optional<std::string> name) {
    installGlass(std::move(name));
}

void ControlTile::setTileSize(ControlTileSize size) {
    if (size_ != size) {
        size_ = size;
        disc_->setSymbol(symbol_, false);
        update();
    }
}

void ControlTile::setSymbol(std::string symbol) {
    if (symbol_ != symbol) {
        symbol_ = std::move(symbol);
        disc_->setSymbol(symbol_, window() != nullptr);
    }
}

void ControlTile::setTitle(std::string title) {
    title_ = std::move(title);
    titleLabel_->setText(title_);
    setNeedsLayout();
}

void ControlTile::setSubtitle(std::string subtitle) {
    subtitle_ = std::move(subtitle);
    subtitleLabel_->setText(subtitle_);
    update();
}

void ControlTile::setOn(bool on, bool animated) {
    if (on_ == on) {
        return;
    }
    on_ = on;
    if (animated && window()) {
        Animation::smooth(changeDuration).perform([&] { update(); });
    } else {
        update();
    }
}

void ControlTile::setOnTintColor(std::optional<Color> color) {
    tint_ = std::move(color);
    update();
}

void ControlTile::setToggle(bool toggle) {
    toggle_ = toggle;
    update();
}

void ControlTile::setDetailHandler(std::function<void()> handler) {
    detailHandler_ = std::move(handler);
    update();
}

void ControlTile::setShowsGlass(bool shows) {
    if (showsGlass_ != shows) {
        showsGlass_ = shows;
        glass_->setEffect(shows ? GlassEffect::effectWithStyle(GlassEffectStyle::Regular) : nullptr);
        setOverrideUserInterfaceStyle(shows ? UserInterfaceStyle::Unspecified : UserInterfaceStyle::Dark);
        update();
    }
}

void ControlTile::setFillColor(Color rest, Color hovered) {
    fill_ = std::move(rest);
    hoveredFill_ = std::move(hovered);
    update();
}

void ControlTile::hovered(HoverGestureRecognizer &recognizer) {
    const bool leaves =
        recognizer.state() == GestureState::Ended || recognizer.state() == GestureState::Cancelled;
    const bool hovered = !leaves && traitCollection().userInterfaceIdiom != UserInterfaceIdiom::Pad;
    if (hovered_ != hovered) {
        hovered_ = hovered;
        const auto tile = std::static_pointer_cast<ControlTile>(shared_from_this());
        // A mask costs a pass of its own: only while the arrow is there.
        texts_->setMask(fade_);
        View::animate(
            hoverDuration,
            [&] { update(); },
            [tile = std::weak_ptr(tile)](bool) {
                if (const auto self = tile.lock(); self && !self->hovered_) {
                    self->texts_->setMask(nullptr);
                }
            }
        );
    }
}

bool ControlTile::showsArrow() const {
    return hovered_ && isEnabled() && hasDetails();
}

bool ControlTile::hasDetails() const {
    return size_ == ControlTileSize::Medium && detailHandler_;
}

void ControlTile::update() {
    const bool on = toggle_ && on_;
    // Without a disc, the tile is what is filled.
    const bool plain = size_ == ControlTileSize::Small;
    const bool inverted = on && plain && !tint_;
    disc_->setColors(
        inverted ? Color::label()
        : on     ? tint_.value_or(Color::systemBlue())
                 : Color::label().withAlphaComponent(plain ? 0 : discAlpha),
        inverted ? Color::systemBackground()
        : on     ? Color::white()
                 : Color::label()
    );
    const bool lit = hovered_ && isEnabled();
    const Color rest = showsGlass_ ? Color::clear() : Color::black().withAlphaComponent(shadeAlpha);
    const Color hovered = showsGlass_ ? Color::label().withAlphaComponent(hoveredAlpha)
                                      : Color::black().withAlphaComponent(hoveredShadeAlpha);
    surface_->setBackgroundColor(lit ? hoveredFill_.value_or(hovered) : fill_.value_or(rest));
    arrow_->setAlpha(showsArrow() ? 1 : 0);
    updateFade();
    disc_->setUserInteractionEnabled(hasDetails());
    disc_->setIsAccessibilityElement(hasDetails());
    disc_->setEnabled(isEnabled());
    const float alpha = isEnabled() ? 1 : disabledAlpha;
    disc_->setAlpha(alpha);
    titleLabel_->setAlpha(plain ? 0 : alpha);
    subtitleLabel_->setAlpha(plain ? 0 : alpha);
    titleLabel_->setNumberOfLines(subtitle_.empty() ? 2 : 1);
    flex_->setLiftEnabled(isEnabled());
    flex_->setFlexEnabled(isEnabled());
    flex_->setGlowEnabled(isEnabled());
    setNeedsLayout();
}

void ControlTile::updateFade() {
    const double width = fade_->bounds().size.width;
    if (width <= 0) {
        return;
    }
    const bool fades = showsArrow();
    const bool reversed =
        effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    fade_->setGradient(
        Gradient::linear(
            {{Color::black(), std::max(0.0, 1 - fadeLength / width)},
             {Color::black().withAlphaComponent(fades ? 0 : 1), 1}},
            {reversed ? 1.0 : 0.0, 0.5},
            {reversed ? 0.0 : 1.0, 0.5}
        )
    );
}

lightmorph::Size ControlTile::sizeThatFits(lightmorph::Size) const {
    constexpr double two = 2 * tileSide + spacing;
    return {
        size_ == ControlTileSize::Small ? tileSide : two, size_ == ControlTileSize::Large ? two : tileSide
    };
}

void ControlTile::layoutSubviews() {
    const auto size = bounds().size;
    const bool large = size_ == ControlTileSize::Large;
    const double radius =
        std::min({size.width / 2, size.height / 2, large ? largeCornerRadius : size.height});
    // The glow takes the shape of the tile's layer.
    layer()->setCornerRadius(radius);
    glass_->setContinuousCornerRadius(radius);
    glass_->setFrame({0, 0, size.width, size.height});
    surface_->setFrame({0, 0, size.width, size.height});
    surface_->layer()->setCornerRadius(radius);
    const bool reversed =
        effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const auto place = [&](View &view, lightmorph::Rect frame) {
        if (reversed) {
            frame.origin.x = size.width - frame.origin.x - frame.size.width;
        }
        view.setFrame(frame);
    };
    if (size_ == ControlTileSize::Small) {
        disc_->setFrame({0, 0, size.width, size.height});
    } else {
        place(*disc_, {inset, large ? inset : (size.height - discSide) / 2, discSide, discSide});
    }
    const auto arrow = arrow_->sizeThatFits(size);
    const double arrowX = size.width - arrowTrailing - arrow.width;
    place(*arrow_, {arrowX, (size.height - arrow.height) / 2, arrow.width, arrow.height});
    const double left = large ? inset : inset + discSide + textSpacing;
    const double width = std::max(0.0, size.width - inset - left);
    place(*texts_, {left, 0, width, size.height});
    fade_->setFrame({0, 0, width, size.height});
    updateFade();
    // By the middle of each line, which are as far apart whatever the font.
    const auto placeLine = [&](Label &label, double middle, double height) {
        label.setFrame({0, middle - height / 2, width, height});
    };
    const double line = titleLabel_->font().lineHeight();
    const double end = large ? size.height - inset - linePitch / 2 + lineOffset : size.height / 2;
    if (subtitle_.empty()) {
        const double title = std::min(titleLabel_->sizeThatFits({width, size.height}).height, 2 * line);
        placeLine(*titleLabel_, large ? end + (line - title) / 2 : end + lineOffset, title);
    } else {
        const double last = large ? end : end + linePitch / 2 + lineOffset;
        placeLine(*titleLabel_, last - linePitch, line);
        placeLine(*subtitleLabel_, last, subtitleLabel_->font().lineHeight());
    }
}

std::shared_ptr<View> ControlTile::hitTest(lightmorph::Point point) {
    const auto hit = Control::hitTest(point);
    return hit && hit != disc_ ? shared_from_this() : hit;
}

void ControlTile::stateDidChange() {
    Control::stateDidChange();
    if (disc_ && disc_->isEnabled() != isEnabled()) {
        update();
    }
}

void ControlTile::performPress() {
    sendActionsForEvents(ControlEvent::TouchUpInside, nullptr);
}

void ControlTile::sendActionsForEvents(ControlEvent events, const Event *event) {
    if (events != ControlEvent::TouchUpInside) {
        Control::sendActionsForEvents(events, event);
    } else if (hasDetails()) {
        const auto handler = detailHandler_;
        handler();
    } else {
        press(event);
    }
}

void ControlTile::press(const Event *event) {
    const auto lifetime = shared_from_this();
    if (toggle_) {
        setOn(!on_, true);
        Control::sendActionsForEvents(ControlEvent::ValueChanged, event);
    }
    Control::sendActionsForEvents(ControlEvent::TouchUpInside, event);
}

std::optional<FocusEffect> ControlTile::focusEffect() const {
    const auto size = bounds().size;
    return FocusEffect{{0, 0, size.width, size.height}, layer()->cornerRadius()};
}

std::string ControlTile::defaultAccessibilityLabel() const {
    return subtitle_.empty() || hasDetails() ? title_ : title_ + ", " + subtitle_;
}

std::string ControlTile::defaultAccessibilityValue() const {
    return hasDetails() ? subtitle_ : toggle_ ? (on_ ? "1" : "0") : std::string();
}

AccessibilityTraits ControlTile::accessibilityRole() const {
    return toggle_ && !hasDetails() ? AccessibilityTraits::ToggleButton : AccessibilityTraits::Button;
}
} // namespace morphglass
