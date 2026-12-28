//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/DisclosureGroup/DisclosureGroup.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Source/Events/FocusSystem/Internal/FocusLift.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Views/CollectionViewListCell/CollectionViewListCell.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/TableView/TableViewCell.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace morphglass {
namespace {
// No limit to the height that content may ask for.
constexpr double unlimited = 1e9;
constexpr double spacing = 8;
// Above and below the label, measured from SwiftUI in iOS 27.
constexpr double margin = 4;
// The chevron itself, without the room around it, ends where the group does.
constexpr double chevronBearing = 1;

class Header final : public Control {
    public:
    std::optional<FocusEffect> focusEffect() const override {
        const auto row = detail::rowFocusEffect(*this);
        return row ? row : Control::focusEffect();
    }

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
    label->setFont(Font::preferredFont(FontTextStyle::Body));
    label->setAdjustsFontForContentSizeCategory(true);
    label->setNumberOfLines(0);
    auto group = create(label, std::move(content));
    group->title_ = std::move(label);
    group->updateColors();
    return group;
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
    header_->setAccessibilityValue(Localization::text("Collapsed"));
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
    chevron_->setImage(
        Image::systemNamed(
            "chevron.forward", ImageSymbolConfiguration::withPointSize(13, ImageSymbolWeight::Bold)
        )
    );
    chevron_->setTintColor(Color::label());
}

void DisclosureGroup::updateColors() {
    if (!title_) {
        return;
    }
    // Among the rows of a list the title is one more of them.
    bool listed = false;
    for (auto view = superview(); view && !listed; view = view->superview()) {
        listed = std::dynamic_pointer_cast<TableViewCell>(view) ||
                 std::dynamic_pointer_cast<CollectionViewListCell>(view);
    }
    title_->setTextColor(listed ? Color::label() : tintColor());
}

void DisclosureGroup::setExpanded(bool expanded, bool animated) {
    if (expanded_ == expanded) {
        return;
    }
    animated = animated && window();
    if (animated && clip_->isHidden()) {
        // It opens from the place where it is closed.
        clip_->setHidden(false);
        View::performWithoutAnimation([this] { layoutIfNeeded(); });
    }
    expanded_ = expanded;
    header_->setAccessibilityValue(
        expanded ? Localization::text("Expanded") : Localization::text("Collapsed")
    );
    const auto lay = [this] {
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
        0.55,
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
    return label_->sizeThatFits({std::max(0.0, width - chevron - spacing), unlimited}).height + 2 * margin;
}

lightmorph::Size DisclosureGroup::sizeThatFits(lightmorph::Size size) const {
    const double width = size.width > 0 ? size.width : 320;
    double height = headerHeight(width);
    if (expanded_) {
        height += content_->sizeThatFits({width, unlimited}).height;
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
    const double inset = chevron.width / 2 - chevronBearing;
    chevron_->setCenter({reversed ? inset : size.width - inset, header / 2});
    const double turn = std::numbers::pi / 2;
    chevron_->setTransform(
        reversed ? lightmorph::Transform3D::rotation(expanded_ ? turn : 2 * turn, 0, 0, 1)
                 : lightmorph::Transform3D::rotation(expanded_ ? turn : 0, 0, 0, 1)
    );
    const double height = content_->sizeThatFits({size.width, unlimited}).height;
    clip_->setFrame({0, header, size.width, expanded_ ? height : 0});
    content_->setFrame({0, 0, size.width, height});
}

void DisclosureGroup::subviewIntrinsicContentSizeDidChange(View &) {
    invalidateIntrinsicContentSize();
    setNeedsLayout();
}

void DisclosureGroup::tintColorDidChange() {
    View::tintColorDidChange();
    updateColors();
}

void DisclosureGroup::didMoveToWindow() {
    View::didMoveToWindow();
    updateColors();
}
} // namespace morphglass
