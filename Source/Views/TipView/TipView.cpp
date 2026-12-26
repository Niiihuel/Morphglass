//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/TipView/TipView.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Source/Controllers/Presentation/Internal/PopoverArrow.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace morphglass {
namespace {
constexpr double unlimited = 1e9;
// Measured in Apple's picture of a tip.
constexpr double margin = 22;
constexpr double topMargin = 18;
constexpr double closeSize = 26;
constexpr double closeMargin = 14;
constexpr double spacing = 12;
constexpr double textSpacing = 3;
constexpr double cornerRadius = 26;
constexpr double imageSize = 28;
constexpr double rowHeight = 44;

// A rounded box with an arrow at the middle of an edge.
Shape balloon(ScreenEdge edge) {
    return Shape::custom(
        "balloon " + std::to_string(static_cast<int>(edge)),
        [edge](lightmorph::Rect rect, const std::vector<double> &) {
            constexpr double length = detail::popover::arrowLength;
            const bool vertical = edge == ScreenEdge::Top || edge == ScreenEdge::Bottom;
            const bool before = edge == ScreenEdge::Top || edge == ScreenEdge::Left;
            auto &size = vertical ? rect.size.height : rect.size.width;
            auto &origin = vertical ? rect.origin.y : rect.origin.x;
            size = std::max(0.0, size - length);
            origin += before ? length : 0;
            const auto box = Shape::roundedRectangle(cornerRadius).path(rect);
            auto arrow = detail::popover::arrowPath();
            const double x = rect.origin.x + rect.size.width / 2;
            const double y = rect.origin.y + rect.size.height / 2;
            switch (edge) {
                case ScreenEdge::Top:
                    arrow.applyTransform(1, 0, 0, 1, x, rect.origin.y);
                    break;
                case ScreenEdge::Left:
                    arrow.applyTransform(0, 1, 1, 0, rect.origin.x, y);
                    break;
                case ScreenEdge::Right:
                    arrow.applyTransform(0, 1, -1, 0, rect.origin.x + rect.size.width, y);
                    break;
                default:
                    arrow.applyTransform(1, 0, 0, -1, x, rect.origin.y + rect.size.height);
                    break;
            }
            lightmorph::PathError error;
            return box
                .booleanWithPath(
                    &arrow,
                    lightmorph::path::BooleanOperation::Union,
                    lightmorph::path::FillRule::NonZero,
                    lightmorph::Path::defaultTolerance,
                    &error
                )
                .value_or(box);
        }
    );
}
} // namespace

std::shared_ptr<TipView> TipView::create(std::shared_ptr<Tip> tip) {
    if (!tip) {
        throw std::invalid_argument("A tip view needs a tip");
    }
    auto view = std::make_shared<TipView>();
    view->install(std::move(tip));
    return view;
}

TipView::~TipView() {
    if (tip_) {
        tip_->removeStatusHandler(handler_);
    }
}

void TipView::install(std::shared_ptr<Tip> tip) {
    tip_ = std::move(tip);
    setClipsToBounds(true);
    layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    balloon_ = ShapeView::create(balloon(ScreenEdge::Bottom), Color::secondarySystemBackground());
    balloon_->setUserInteractionEnabled(false);
    addSubview(balloon_);
    const auto &content = tip_->content();
    image_ = std::make_shared<ImageView>();
    image_->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
    addSubview(image_);
    title_ = std::make_shared<Label>();
    title_->setText(content.title);
    title_->setFont(Font::systemFont(17, FontWeight::Semibold));
    title_->setNumberOfLines(0);
    addSubview(title_);
    message_ = std::make_shared<Label>();
    message_->setText(content.message);
    message_->setFont(Font::systemFont(15));
    message_->setTextColor(Color::secondaryLabel());
    message_->setNumberOfLines(0);
    addSubview(message_);
    close_ = std::make_shared<Button>();
    const auto cross =
        Image::systemNamed("xmark", ImageSymbolConfiguration::withPointSize(12, ImageSymbolWeight::Bold));
    close_->setImage(cross ? cross->withTintColor(Color::secondaryLabel()) : nullptr);
    close_->setBackgroundColor(Color::secondarySystemFill());
    close_->layer()->setCornerRadius(closeSize / 2);
    close_->addAction(
        [this](const std::shared_ptr<Control> &) { tip_->invalidate(Tip::InvalidationReason::Closed); },
        ControlEvent::TouchUpInside
    );
    addSubview(close_);
    for (size_t index = 0; index < content.actions.size(); ++index) {
        Row row{std::make_shared<View>(), std::make_shared<Button>(ButtonType::System)};
        row.line->setBackgroundColor(Color::separator());
        row.button->setTitle(content.actions[index].title);
        row.button->setContentHorizontalAlignment(ButtonHorizontalAlignment::Leading);
        row.button->addAction(
            [this, index](const std::shared_ptr<Control> &) {
                const auto lifetime = shared_from_this();
                const auto tip = tip_;
                if (const auto &handler = tip->content().actions[index].handler) {
                    handler(*tip);
                }
            },
            ControlEvent::TouchUpInside
        );
        addSubview(row.line);
        addSubview(row.button);
        rows_.push_back(std::move(row));
    }
    updateBackground();
    updateImage();
    setHidden(!isShown());
    handler_ = tip_->addStatusHandler([this](Tip &) { statusDidChange(); });
}

bool TipView::isShown() const {
    return tip_->status() == Tip::Status::Available;
}

void TipView::setShowsBackground(bool shows) {
    showsBackground_ = shows;
    updateBackground();
}

void TipView::setArrowEdge(ScreenEdge edge) {
    arrowEdge_ = edge;
    updateBackground();
}

void TipView::updateBackground() {
    const bool arrow = showsBackground_ && arrowEdge_ != ScreenEdge::None;
    const bool box = showsBackground_ && !arrow;
    setBackgroundColor(box ? Color::secondarySystemBackground() : Color::clear());
    layer()->setCornerRadius(box ? cornerRadius : 0);
    balloon_->setHidden(!arrow);
    if (arrow) {
        balloon_->setShape(balloon(arrowEdge_));
    }
    invalidateIntrinsicContentSize();
    setNeedsLayout();
}

EdgeInsets TipView::arrowInsets() const {
    const auto at = [this](ScreenEdge edge) {
        return showsBackground_ && arrowEdge_ == edge ? detail::popover::arrowLength : 0.0;
    };
    return {at(ScreenEdge::Top), at(ScreenEdge::Left), at(ScreenEdge::Bottom), at(ScreenEdge::Right)};
}

void TipView::updateImage() {
    const auto &image = tip_->content().image;
    image_->setImage(image ? image->withTintColor(tintColor()) : nullptr);
}

void TipView::tintColorDidChange() {
    View::tintColorDidChange();
    if (tip_) {
        updateImage();
    }
}

void TipView::didMoveToWindow() {
    View::didMoveToWindow();
    const bool displayed = window() && isShown();
    if (displayed == displayed_) {
        return;
    }
    displayed_ = displayed;
    if (displayed) {
        tip_->displayBegan();
    } else {
        tip_->displayEnded();
    }
}

void TipView::statusDidChange() {
    const bool shown = isShown();
    if (window() && shown != displayed_) {
        displayed_ = shown;
        if (shown) {
            tip_->displayBegan();
        }
    }
    const auto lay = [this, shown] {
        setAlpha(shown ? 1 : 0);
        invalidateIntrinsicContentSize();
        if (const auto window = this->window()) {
            // What is around it takes its new place in the same animation.
            window->layoutIfNeeded();
        }
    };
    if (!window()) {
        setHidden(!shown);
        lay();
        return;
    }
    if (shown) {
        View::performWithoutAnimation([this] {
            setAlpha(0);
            setHidden(false);
        });
    }
    const std::weak_ptr<TipView> weak = std::static_pointer_cast<TipView>(shared_from_this());
    View::animateSpring(0.4, 0, 0, 0, {}, lay, [weak](bool) {
        if (const auto view = weak.lock(); view && !view->isShown()) {
            view->setHidden(true);
            view->invalidateIntrinsicContentSize();
        }
    });
}

double TipView::arrange(double width, bool places) const {
    const bool reversed =
        effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const auto arrow = arrowInsets();
    width = std::max(0.0, width - arrow.left - arrow.right);
    const auto place = [&](View &view, lightmorph::Rect frame) {
        if (reversed) {
            frame.origin.x = width - frame.origin.x - frame.size.width;
        }
        frame.origin.x += arrow.left;
        frame.origin.y += arrow.top;
        view.setFrame(frame);
    };
    const double left = margin + (tip_->content().image ? imageSize + spacing : 0);
    const double text = std::max(1.0, width - left - closeSize - closeMargin);
    const double title = std::ceil(title_->sizeThatFits({text, unlimited}).height);
    const double message = message_->text().empty()
                               ? 0
                               : std::ceil(message_->sizeThatFits({text, unlimited}).height) + textSpacing;
    double y = topMargin + std::max(title + message, tip_->content().image ? imageSize : 0) + margin;
    if (places) {
        place(*image_, {margin, topMargin, imageSize, imageSize});
        // A title alone is beside the middle of its image.
        const double top = message == 0 && tip_->content().image
                               ? topMargin + std::max(0.0, (imageSize - title) / 2)
                               : topMargin;
        place(*title_, {left, top, text, title});
        place(*message_, {left, top + title + textSpacing, text, std::max(0.0, message - textSpacing)});
        place(*close_, {width - closeSize - closeMargin, closeMargin, closeSize, closeSize});
    }
    for (const auto &row : rows_) {
        if (places) {
            const double hair = 1 / std::max(1.0, traitCollection().displayScale);
            place(*row.line, {left, y - 1, std::max(0.0, width - left - margin), hair});
            place(*row.button, {left, y, std::max(0.0, width - left - margin), rowHeight});
        }
        y += rowHeight;
    }
    return y + arrow.top + arrow.bottom;
}

lightmorph::Size TipView::sizeThatFits(lightmorph::Size size) const {
    const double width = size.width > 0 ? size.width : 320;
    return {width, isShown() ? arrange(width, false) : 0};
}

void TipView::layoutSubviews() {
    View::layoutSubviews();
    // Its content stays as it is while the box closes over it.
    arrange(detail::ViewAnimationState::finalBounds(*this).size.width, true);
    balloon_->setFrame({0, 0, bounds().size.width, bounds().size.height});
}
} // namespace morphglass
