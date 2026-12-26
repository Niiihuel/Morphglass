//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Views/DisclosureGroup/DisclosureGroup.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "UiUi/Application/Window.h"
#include "UiUi/Views/Control/Control.h"
#include "UiUi/Views/ImageView/ImageView.h"
#include "UiUi/Views/Label/Label.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace uiui {
namespace {
// No limit to the height that content may ask for.
constexpr double unlimited = 1e9;
constexpr double spacing = 8;

class Header final : public Control {
    protected:
    void stateDidChange() override {
        Control::stateDidChange();
        setAlpha(isHighlighted() ? 0.5 : 1);
    }
};
} // namespace

std::shared_ptr<DisclosureGroup> DisclosureGroup::create(std::string title, std::shared_ptr<View> content) {
    auto label = std::make_shared<Label>();
    label->setText(std::move(title));
    label->setNumberOfLines(0);
    return create(std::move(label), std::move(content));
}

std::shared_ptr<DisclosureGroup>
DisclosureGroup::create(std::shared_ptr<View> label, std::shared_ptr<View> content) {
    if (!label || !content) {
        throw std::invalid_argument("A disclosure group needs a label and its content");
    }
    auto group = std::make_shared<DisclosureGroup>();
    group->install(std::move(label), std::move(content));
    return group;
}

void DisclosureGroup::install(std::shared_ptr<View> label, std::shared_ptr<View> content) {
    label_ = std::move(label);
    content_ = std::move(content);
    clip_ = std::make_shared<View>();
    clip_->setClipsToBounds(true);
    clip_->addSubview(content_);
    clip_->setHidden(true);
    addSubview(clip_);
    header_ = std::make_shared<Header>();
    header_->addSubview(label_);
    label_->setUserInteractionEnabled(false);
    chevron_ = std::make_shared<ImageView>();
    header_->addSubview(chevron_);
    header_->addAction(
        [this](const std::shared_ptr<Control> &) {
            const auto lifetime = shared_from_this();
            setExpanded(!expanded_, true);
            if (handler_) {
                handler_(expanded_);
            }
        },
        ControlEvent::TouchUpInside
    );
    addSubview(header_);
    updateChevron();
}

void DisclosureGroup::updateChevron() {
    if (!chevron_) {
        return;
    }
    const auto symbol = Image::systemNamed(
        "chevron.forward", ImageSymbolConfiguration::withPointSize(13, ImageSymbolWeight::Semibold)
    );
    chevron_->setImage(symbol ? symbol->withTintColor(tintColor()) : nullptr);
    setNeedsLayout();
}

void DisclosureGroup::setExpanded(bool expanded, bool animated) {
    if (expanded_ == expanded) {
        return;
    }
    animated = animated && window();
    if (animated && clip_->isHidden()) {
        // It opens from the place where it is closed.
        clip_->setHidden(false);
        View::performWithoutAnimation([this] {
            clip_->setAlpha(0);
            layoutIfNeeded();
        });
    }
    expanded_ = expanded;
    const auto lay = [this] {
        clip_->setAlpha(expanded_ ? 1 : 0);
        invalidateIntrinsicContentSize();
        setNeedsLayout();
        layoutIfNeeded();
    };
    if (!animated) {
        clip_->setHidden(!expanded_);
        lay();
        return;
    }
    const std::weak_ptr<DisclosureGroup> weak = std::static_pointer_cast<DisclosureGroup>(shared_from_this());
    View::animateSpring(
        0.5,
        0,
        0,
        0,
        AnimationOptions(AnimationCurve::EaseInOut, 1, false, false, false, true),
        [this, lay] {
            lay();
            // The views around it take their new places in the same animation.
            window()->layoutIfNeeded();
        },
        [weak](bool) {
            const auto group = weak.lock();
            if (group && !group->expanded_) {
                group->clip_->setHidden(true);
            }
        }
    );
}

double DisclosureGroup::headerHeight(double width) const {
    const double chevron = chevron_->sizeThatFits({}).width;
    return std::ceil(label_->sizeThatFits({std::max(0.0, width - chevron - spacing), unlimited}).height);
}

ipr::Size DisclosureGroup::sizeThatFits(ipr::Size size) const {
    const double width = size.width > 0 ? size.width : 320;
    double height = headerHeight(width);
    if (expanded_) {
        height += spacing + std::ceil(content_->sizeThatFits({width, unlimited}).height);
    }
    return {width, height};
}

void DisclosureGroup::layoutSubviews() {
    View::layoutSubviews();
    // The view lays itself out during its own animations, so it goes by where they end.
    const auto size = detail::ViewAnimationState::finalBounds(*this).size;
    const bool reversed =
        effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const double header = headerHeight(size.width);
    const auto chevron = chevron_->sizeThatFits({});
    header_->setFrame({0, 0, size.width, header});
    const double text = std::max(0.0, size.width - chevron.width - spacing);
    label_->setFrame({reversed ? size.width - text : 0, 0, text, header});
    chevron_->setBounds({0, 0, chevron.width, chevron.height});
    chevron_->setCenter({reversed ? chevron.width / 2 : size.width - chevron.width / 2, header / 2});
    const double turn = std::numbers::pi / 2;
    chevron_->setTransform(
        reversed ? ipr::Transform3D::rotation(expanded_ ? turn : 2 * turn, 0, 0, 1)
                 : ipr::Transform3D::rotation(expanded_ ? turn : 0, 0, 0, 1)
    );
    const double height = std::ceil(content_->sizeThatFits({size.width, unlimited}).height);
    clip_->setFrame({0, header + spacing, size.width, expanded_ ? height : 0});
    content_->setFrame({0, 0, size.width, height});
}

void DisclosureGroup::subviewIntrinsicContentSizeDidChange(View &) {
    invalidateIntrinsicContentSize();
    setNeedsLayout();
}

void DisclosureGroup::tintColorDidChange() {
    View::tintColorDidChange();
    updateChevron();
}

void DisclosureGroup::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    updateChevron();
}
} // namespace uiui
