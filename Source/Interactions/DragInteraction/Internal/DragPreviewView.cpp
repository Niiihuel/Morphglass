//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Interactions/DragInteraction/Internal/DragPreviewView.h"
#include "Source/Interactions/PointerInteraction/Internal/PointerEffectPlatterView/PointerEffectPlatterView.h"
#include "UiUi/Application/Window.h"
#include "UiUi/Views/ImageView/ImageView.h"
#include "UiUi/Views/Label/Label.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace uiui::detail {
namespace {
// The lift of a context menu's preview, as measured on iOS 26.2.
constexpr double liftDuration = 0.32;
constexpr double liftBounce = 0.2;
// A lifted view grows this much on its longer side, up to a tenth.
constexpr double liftGrowth = 10;
constexpr double shadowRadius = 20;
constexpr float shadowOpacity = 0.25f;
constexpr double settleDuration = 0.35;
constexpr double badgeSize = 26;
// The views seen of a pile, and how each lies under the one above.
constexpr size_t pileSize = 3;
constexpr double pileOffset = 5;
constexpr double pileAngle = 4 * std::numbers::pi / 180;

ipr::Transform3D scaled(double scale, double angle = 0) {
    ipr::Transform3D transform;
    transform.m11 = scale * std::cos(angle);
    transform.m12 = scale * std::sin(angle);
    transform.m21 = -transform.m12;
    transform.m22 = transform.m11;
    return transform;
}
} // namespace

std::shared_ptr<DragPreviewView> DragPreviewView::create(
    const std::shared_ptr<Window> &window, const std::vector<TargetedPreview> &previews, ipr::Point location
) {
    std::shared_ptr<DragPreviewView> view(new DragPreviewView());
    view->layer()->setName("DragPreview");
    view->setUserInteractionEnabled(false);
    view->start_ = location;
    View::performWithoutAnimation([&] {
        view->setFrame(window->bounds());
        window->addSubview(view);
        for (const auto &preview : previews) {
            view->add(preview);
        }
    });
    return view;
}

void DragPreviewView::add(const TargetedPreview &preview) {
    const auto size = preview.size();
    const auto center = centerOf(preview.target());
    const auto source = preview.view();
    if (!center || !source || size.width <= 0 || size.height <= 0) {
        return;
    }
    Item item{.source = source, .preview = preview};
    item.liftedScale = 1 + std::min(0.1, liftGrowth / std::max(size.width, size.height));
    item.platter = std::make_shared<View>();
    item.platter->setBounds({0, 0, size.width, size.height});
    item.platter->setCenter(*center);
    item.shadow = std::make_shared<View>();
    item.shadow->setFrame({0, 0, size.width, size.height});
    item.shadow->setAlpha(0);
    item.shadow->layer()->setShadowColor({0, 0, 0, 1});
    item.shadow->layer()->setShadowRadius(shadowRadius);
    item.shadow->layer()->setShadowOffset({0, shadowRadius / 2});
    item.shadow->layer()->setShadowOpacity(shadowOpacity);
    item.shadow->layer()->setShadowPathIsBounds(true);
    item.shadow->layer()->setCornerRadii(source->layer()->cornerRadii());
    item.platter->addSubview(item.shadow);
    if (const auto &color = preview.parameters().backgroundColor) {
        const auto background = std::make_shared<View>();
        background->setFrame({0, 0, size.width, size.height});
        background->layer()->setCornerRadii(source->layer()->cornerRadii());
        background->setBackgroundColor(*color);
        item.platter->addSubview(background);
    }
    if (preview.sourceViewIsInViewHierarchy()) {
        item.portal = std::make_shared<PointerEffectPlatterView>(preview);
        item.portal->setUp();
        item.platter->addSubview(item.portal);
    } else {
        item.platter->addSubview(source);
        source->setFrame({0, 0, size.width, size.height});
    }
    // The first one is on top.
    insertSubview(item.platter, 0);
    items_.push_back(std::move(item));
}

std::optional<ipr::Point> DragPreviewView::centerOf(const PreviewTarget &target) const {
    const auto container = target.container.lock();
    const auto owner = superview();
    const auto point =
        container && owner ? container->convertPointToView(target.center, owner) : std::nullopt;
    return point ? std::optional(ipr::Point{point->x - translation_.x, point->y - translation_.y})
                 : std::nullopt;
}

void DragPreviewView::lift() {
    View::animateSpring(liftDuration, liftBounce, 0, 0, {}, [this] {
        for (const auto &item : items_) {
            item.platter->setTransform(scaled(item.liftedScale));
            item.shadow->setAlpha(1);
        }
    });
}

void DragPreviewView::gather() {
    for (const auto &item : items_) {
        if (item.portal) {
            item.portal->setHidesSource(false);
        }
    }
    if (items_.size() < 2) {
        return;
    }
    View::animateSpring(0.3, 0, 0, 0, {}, [this] {
        const auto center = items_.front().platter->center();
        for (size_t index = 1; index < items_.size(); ++index) {
            const auto &item = items_[index];
            const double side = index % 2 == 0 ? -1 : 1;
            const double depth = static_cast<double>(std::min(index, pileSize - 1));
            item.platter->setCenter({center.x + side * pileOffset * depth, center.y + pileOffset * depth});
            item.platter->setTransform(scaled(item.liftedScale, side * pileAngle));
            item.platter->setAlpha(index < pileSize ? 1 : 0);
        }
    });
}

void DragPreviewView::follow(ipr::Point location) {
    translation_ = {location.x - start_.x, location.y - start_.y};
    View::performWithoutAnimation([this] {
        setTransform(ipr::Transform3D::translation(translation_.x, translation_.y));
    });
}

void DragPreviewView::setBadge(DropOperation operation, size_t count) {
    if (items_.empty() || shown_ == std::pair(operation, count)) {
        return;
    }
    shown_ = {operation, count};
    const bool copies = operation == DropOperation::Copy;
    const bool forbidden = operation == DropOperation::Forbidden;
    const bool shows = copies || forbidden || count > 1;
    if (!badge_ && !shows) {
        return;
    }
    if (!badge_) {
        View::performWithoutAnimation([this] {
            badge_ = std::make_shared<View>();
            badge_->layer()->setName("DragBadge");
            badge_->layer()->setCornerRadius(badgeSize / 2);
            badge_->layer()->setShadowColor({0, 0, 0, 1});
            badge_->layer()->setShadowOffset({0, 2});
            badge_->layer()->setShadowRadius(6);
            badge_->layer()->setShadowOpacity(shadowOpacity);
            count_ = std::make_shared<Label>();
            count_->setFont(Font::systemFont(14, FontWeight::Bold));
            count_->setTextColor(Color::white());
            count_->setTextAlignment(TextAlignment::Center);
            badge_->addSubview(count_);
            symbol_ = std::make_shared<ImageView>();
            symbol_->setTintColor(Color::white());
            symbol_->setContentGravity(ipr::ContentGravity::Center);
            badge_->addSubview(symbol_);
            badge_->setAlpha(0);
            badge_->setTransform(scaled(0.2));
            items_.front().platter->addSubview(badge_);
        });
    }
    if (shows) {
        View::performWithoutAnimation([&] {
            const bool counts = count > 1 && !forbidden;
            count_->setHidden(!counts);
            symbol_->setHidden(counts);
            count_->setText(std::to_string(count));
            symbol_->setImage(
                Image::systemNamed(
                    forbidden ? "nosign" : "plus",
                    ImageSymbolConfiguration::withPointSize(14, ImageSymbolWeight::Bold)
                )
            );
            const double width =
                counts ? std::max(badgeSize, std::ceil(count_->sizeThatFits({120, 0}).width) + 14)
                       : badgeSize;
            badge_->setBounds({0, 0, width, badgeSize});
            count_->setFrame({0, 0, width, badgeSize});
            symbol_->setFrame({0, 0, width, badgeSize});
            badge_->setCenter({items_.front().platter->bounds().size.width - 4, 4});
        });
    }
    View::animateSpring(0.3, 0, 0, 0, {}, [&] {
        badge_->setBackgroundColor(
            copies      ? Color::systemGreen()
            : forbidden ? Color::systemGray()
                        : Color::systemBlue()
        );
        badge_->setAlpha(shows ? 1 : 0);
        badge_->setTransform(scaled(shows ? 1 : 0.2));
    });
}

void DragPreviewView::returnToSources(std::function<void()> completion) {
    remove(std::move(completion), [this] {
        for (const auto &item : items_) {
            // What it came from may be gone.
            const auto center = centerOf(item.preview.target());
            if (center) {
                item.platter->setCenter(*center);
            }
            item.platter->setTransform({});
            item.platter->setAlpha(center ? 1 : 0);
            item.shadow->setAlpha(0);
        }
    });
}

void DragPreviewView::dropInto(
    const std::vector<std::optional<TargetedPreview>> &places, std::function<void()> completion
) {
    View::performWithoutAnimation([this] {
        for (const auto &item : items_) {
            // A layer that is in no window is not drawn by others.
            if (item.portal && !item.preview.sourceViewIsInViewHierarchy() && !item.source->superview()) {
                item.portal->removeFromSuperview();
                item.platter->addSubview(item.source);
                const auto size = item.platter->bounds().size;
                item.source->setFrame({0, 0, size.width, size.height});
            }
        }
    });
    remove(std::move(completion), [&] {
        for (size_t index = 0; index < items_.size(); ++index) {
            const auto &item = items_[index];
            const auto *place = index < places.size() && places[index] ? &*places[index] : nullptr;
            const auto center = place ? centerOf(place->target()) : std::nullopt;
            item.shadow->setAlpha(0);
            if (!center) {
                item.platter->setAlpha(0);
                item.platter->setTransform(scaled(0.5));
                continue;
            }
            const auto size = item.platter->bounds().size;
            const auto target = place->sizeRespectingTransforms(place->size());
            item.platter->setCenter(*center);
            item.platter->setTransform(
                scaled(std::min(target.width / size.width, target.height / size.height))
            );
        }
    });
}

void DragPreviewView::remove(std::function<void()> completion, const std::function<void()> &animations) {
    const auto lifetime = std::static_pointer_cast<DragPreviewView>(shared_from_this());
    View::animateSpring(
        settleDuration,
        0,
        0,
        0,
        {},
        [&] {
            animations();
            if (badge_) {
                badge_->setAlpha(0);
                badge_->setTransform(scaled(0.2));
            }
        },
        [lifetime, completion = std::move(completion)](bool) {
            lifetime->removeFromSuperview();
            completion();
        }
    );
}
} // namespace uiui::detail
