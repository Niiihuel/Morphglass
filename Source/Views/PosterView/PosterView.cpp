//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/PosterView/PosterView.h"
#include "Source/Application/Internal/TelevisionMeasures.h"
#include "Morphglass/Animation/ViewAnimation/ViewAnimation.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace morphglass {
namespace {
constexpr double unlimited = 1e9;
constexpr double defaultRatio = 9.0 / 16;
constexpr double cornerRadius = 12;
constexpr double titleSpacing = 6;
constexpr double defaultWidth = 160;

// Measured in tvOS 26: the room that the picture comes closer into, and how long it takes.
constexpr double televisionCornerRadius = 20;
constexpr double televisionSideMargin = 20;
constexpr double televisionTopMargin = 11;
constexpr double televisionWidth = 320;
constexpr double televisionFontSize = 31;
constexpr double gainDuration = 0.12;
constexpr double lossDuration = 0.5;

constexpr double pressedAlpha = 0.6;
constexpr double pressDuration = 0.15;

double cornerRadiusFor(const View &view) {
    return detail::isTelevision(view.traitCollection()) ? televisionCornerRadius : cornerRadius;
}

Color cardColor() {
    return Color::dynamic([](const TraitCollection &traits) {
        return detail::isTelevision(traits) ? detail::television::fillColor()
                                            : Color::secondarySystemBackground();
    });
}

void setPressed(const std::shared_ptr<View> &view, const Control &control) {
    // On a television the lift shows it.
    const bool pressed = control.isHighlighted() && !detail::isTelevision(control.traitCollection());
    const double alpha = !control.isEnabled() ? 0.5 : pressed ? pressedAlpha : 1;
    if (view->alpha() != alpha) {
        View::animate(pressDuration, 0, {}, [&] { view->setAlpha(alpha); });
    }
}
} // namespace

std::shared_ptr<PosterView>
PosterView::create(std::shared_ptr<const Image> image, std::string title, std::string subtitle) {
    auto poster = std::make_shared<PosterView>();
    poster->install();
    poster->setImage(std::move(image));
    poster->setTitle(std::move(title));
    poster->setSubtitle(std::move(subtitle));
    return poster;
}

void PosterView::install() {
    picture_ = std::make_shared<View>();
    picture_->setUserInteractionEnabled(false);
    clip_ = std::make_shared<View>();
    clip_->setClipsToBounds(true);
    clip_->setBackgroundColor(Color::secondarySystemFill());
    clip_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    image_ = std::make_shared<ImageView>();
    image_->setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
    content_ = std::make_shared<View>();
    clip_->addSubview(image_);
    clip_->addSubview(content_);
    picture_->addSubview(clip_);
    addSubview(picture_);
    for (auto *label : {&title_, &subtitle_}) {
        *label = std::make_shared<Label>();
        (*label)->setUserInteractionEnabled(false);
        addSubview(*label);
    }
    updateFonts();
    updateColors();
}

void PosterView::setImage(std::shared_ptr<const Image> image) {
    image_->setImage(std::move(image));
    invalidateIntrinsicContentSize();
    setNeedsLayout();
}

void PosterView::setTitle(std::string title) {
    titleText_ = std::move(title);
    title_->setText(titleText_);
    invalidateIntrinsicContentSize();
    setNeedsLayout();
}

void PosterView::setSubtitle(std::string subtitle) {
    subtitleText_ = std::move(subtitle);
    subtitle_->setText(subtitleText_);
    invalidateIntrinsicContentSize();
    setNeedsLayout();
}

void PosterView::setAspectRatio(std::optional<double> ratio) {
    ratio_ = ratio && std::isfinite(*ratio) && *ratio > 0 ? ratio : std::nullopt;
    invalidateIntrinsicContentSize();
    setNeedsLayout();
}

void PosterView::updateFonts() {
    const bool television = detail::isTelevision(traitCollection());
    const auto font = television ? Font::systemFont(televisionFontSize, FontWeight::Medium)
                                 : Font::preferredFont(FontTextStyle::Subheadline, traitCollection());
    title_->setFont(font);
    subtitle_->setFont(font);
    const auto alignment = television ? TextAlignment::Center : TextAlignment::Natural;
    title_->setTextAlignment(alignment);
    subtitle_->setTextAlignment(alignment);
}

void PosterView::updateColors() {
    // The one with the focus is what is read.
    const bool dims = detail::isTelevision(traitCollection()) && !isFocused();
    title_->setTextColor(dims ? Color::secondaryLabel() : Color::label());
    subtitle_->setTextColor(isFocused() ? Color::label() : Color::secondaryLabel());
}

lightmorph::Rect PosterView::pictureFrame(double width) const {
    const bool television = detail::isTelevision(traitCollection());
    const double side = television ? televisionSideMargin : 0;
    const auto image = image_->image() ? image_->image()->size() : lightmorph::Size{};
    const double ratio = ratio_.value_or(image.width > 0 ? image.height / image.width : defaultRatio);
    const double inner = std::max(0.0, width - 2 * side);
    return {side, television ? televisionTopMargin : 0, inner, std::round(inner * ratio)};
}

lightmorph::Size PosterView::sizeThatFits(lightmorph::Size size) const {
    const bool television = detail::isTelevision(traitCollection());
    const double width = size.width > 0 && size.width < unlimited ? size.width
                         : television                             ? televisionWidth
                                                                  : defaultWidth;
    const auto picture = pictureFrame(width);
    double height = picture.origin.y + picture.size.height;
    double texts = 0;
    for (const auto &[label, text] :
         {std::pair{&title_, &titleText_}, std::pair{&subtitle_, &subtitleText_}}) {
        texts += text->empty() ? 0 : std::ceil((*label)->sizeThatFits({}).height);
    }
    if (television) {
        height += televisionTopMargin;
    } else if (texts > 0) {
        height += titleSpacing;
    }
    return {width, height + texts};
}

void PosterView::layoutSubviews() {
    Control::layoutSubviews();
    const bool television = detail::isTelevision(traitCollection());
    const auto size = bounds().size;
    const auto frame = pictureFrame(size.width);
    // The lift has a transform of its own.
    picture_->setBounds({0, 0, frame.size.width, frame.size.height});
    picture_->setCenter({frame.origin.x + frame.size.width / 2, frame.origin.y + frame.size.height / 2});
    clip_->setFrame({0, 0, frame.size.width, frame.size.height});
    clip_->layer()->setCornerRadius(cornerRadiusFor(*this));
    image_->setFrame(clip_->bounds());
    content_->setFrame(clip_->bounds());
    double y = frame.origin.y + frame.size.height;
    if (!television) {
        y += titleSpacing;
    } else if (isFocused()) {
        // Below where the picture ends then.
        y += televisionTopMargin;
    }
    for (const auto &[label, text] :
         {std::pair{&title_, &titleText_}, std::pair{&subtitle_, &subtitleText_}}) {
        const double height = text->empty() ? 0 : std::ceil((*label)->sizeThatFits({}).height);
        (*label)->setFrame({0, y, size.width, height});
        y += height;
    }
}

void PosterView::stateDidChange() {
    Control::stateDidChange();
    if (picture_) {
        setPressed(picture_, *this);
    }
}

std::optional<FocusEffect> PosterView::focusEffect() const {
    const auto size = picture_->bounds().size;
    return FocusEffect{
        {0, 0, size.width, size.height}, cornerRadiusFor(*this), picture_, FocusStyle::Picture
    };
}

void PosterView::focusDidChange(bool focused) {
    Control::focusDidChange(focused);
    updateColors();
    if (!detail::isTelevision(traitCollection())) {
        return;
    }
    setNeedsLayout();
    if (window()) {
        View::animate(
            focused ? gainDuration : lossDuration,
            0,
            AnimationOptions().withTimingCurve({0.25, 0.1, 0.25, 1}),
            [this] { layoutIfNeeded(); }
        );
    }
}

void PosterView::traitCollectionDidChange(const TraitCollection &previous) {
    Control::traitCollectionDidChange(previous);
    if (title_ && (previous.userInterfaceIdiom != traitCollection().userInterfaceIdiom ||
                   previous.preferredContentSizeCategory != traitCollection().preferredContentSizeCategory)) {
        updateFonts();
        updateColors();
        invalidateIntrinsicContentSize();
        setNeedsLayout();
    }
}

std::string PosterView::defaultAccessibilityLabel() const {
    return subtitleText_.empty() ? titleText_
           : titleText_.empty()  ? subtitleText_
                                 : titleText_ + ", " + subtitleText_;
}

std::shared_ptr<CardView> CardView::create(std::shared_ptr<View> content) {
    auto card = std::make_shared<CardView>();
    card->surface_ = std::make_shared<View>();
    card->surface_->setUserInteractionEnabled(false);
    card->surface_->setClipsToBounds(true);
    card->surface_->setBackgroundColor(cardColor());
    card->surface_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    card->content_ = content ? std::move(content) : std::make_shared<View>();
    card->surface_->addSubview(card->content_);
    card->addSubview(card->surface_);
    return card;
}

lightmorph::Size CardView::sizeThatFits(lightmorph::Size size) const {
    return content_->sizeThatFits(size);
}

void CardView::layoutSubviews() {
    Control::layoutSubviews();
    const auto size = bounds().size;
    surface_->layer()->setCornerRadius(cornerRadiusFor(*this));
    surface_->setFrame({0, 0, size.width, size.height});
    content_->setFrame({0, 0, size.width, size.height});
}

void CardView::focusDidChange(bool focused) {
    Control::focusDidChange(focused);
    // The plate of the focus takes the place of its own.
    const bool plate = focused && detail::isTelevision(traitCollection());
    View::animate(gainDuration, 0, {}, [&] {
        surface_->setBackgroundColor(plate ? Color::clear() : cardColor());
    });
}

void CardView::stateDidChange() {
    Control::stateDidChange();
    if (surface_) {
        setPressed(surface_, *this);
    }
}

std::optional<FocusEffect> CardView::focusEffect() const {
    const auto size = bounds().size;
    return FocusEffect{{0, 0, size.width, size.height}, cornerRadiusFor(*this), nullptr, FocusStyle::Card};
}
} // namespace morphglass
