//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Views/TipView/TipView.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "UiUi/Application/Window.h"
#include "UiUi/Views/Button/Button.h"
#include "UiUi/Views/ImageView/ImageView.h"
#include "UiUi/Views/Label/Label.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace uiui {
namespace {
constexpr double unlimited = 1e9;
constexpr double padding = 16;
constexpr double spacing = 12;
constexpr double textSpacing = 3;
constexpr double cornerRadius = 26;
constexpr double imageSize = 28;
constexpr double closeSize = 28;
constexpr double rowHeight = 44;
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
    layer()->setCornerCurve(ipr::CornerCurve::Continuous);
    const auto &content = tip_->content();
    image_ = std::make_shared<ImageView>();
    image_->setContentGravity(ipr::ContentGravity::ResizeAspect);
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
    close_->setImage(
        Image::systemNamed("xmark", ImageSymbolConfiguration::withPointSize(13, ImageSymbolWeight::Semibold))
            ->withTintColor(Color::tertiaryLabel())
    );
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
    setShowsBackground(true);
    updateImage();
    setHidden(!isShown());
    handler_ = tip_->addStatusHandler([this](Tip &) { statusDidChange(); });
}

bool TipView::isShown() const {
    return tip_->status() == Tip::Status::Available;
}

void TipView::setShowsBackground(bool shows) {
    setBackgroundColor(shows ? Color::secondarySystemBackground() : Color::clear());
    layer()->setCornerRadius(shows ? cornerRadius : 0);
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
    const auto place = [&](View &view, ipr::Rect frame) {
        if (reversed) {
            frame.origin.x = width - frame.origin.x - frame.size.width;
        }
        view.setFrame(frame);
    };
    const double left = padding + (tip_->content().image ? imageSize + spacing : 0);
    const double text = std::max(1.0, width - left - closeSize - padding);
    const double title = std::ceil(title_->sizeThatFits({text, unlimited}).height);
    const double message = message_->text().empty()
                               ? 0
                               : std::ceil(message_->sizeThatFits({text, unlimited}).height) + textSpacing;
    double y = padding + std::max(title + message, tip_->content().image ? imageSize : 0) + padding;
    if (places) {
        place(*image_, {padding, padding, imageSize, imageSize});
        // A title alone is beside the middle of its image.
        const double top = message == 0 && tip_->content().image
                               ? padding + std::max(0.0, (imageSize - title) / 2)
                               : padding;
        place(*title_, {left, top, text, title});
        place(*message_, {left, top + title + textSpacing, text, std::max(0.0, message - textSpacing)});
        place(*close_, {width - closeSize - 10, 10, closeSize, closeSize});
    }
    for (const auto &row : rows_) {
        if (places) {
            const double hair = 1 / std::max(1.0, traitCollection().displayScale);
            place(*row.line, {left, y - 1, std::max(0.0, width - left - padding), hair});
            place(*row.button, {left, y, std::max(0.0, width - left - padding), rowHeight});
        }
        y += rowHeight;
    }
    return y;
}

ipr::Size TipView::sizeThatFits(ipr::Size size) const {
    const double width = size.width > 0 ? size.width : 320;
    return {width, isShown() ? arrange(width, false) : 0};
}

void TipView::layoutSubviews() {
    View::layoutSubviews();
    // Its content stays as it is while the box closes over it.
    arrange(detail::ViewAnimationState::finalBounds(*this).size.width, true);
}
} // namespace uiui
