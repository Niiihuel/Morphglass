//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Interactions/DragInteraction/Internal/DragPreviewView.h"
#include "Source/Interactions/PointerInteraction/Internal/PointerEffectPlatterView/PointerEffectPlatterView.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace morphglass::detail {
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
constexpr double desktopAlpha = 0.9;
constexpr double desktopShadowRadius = 8.5;
constexpr double desktopShadowOffset = 3;
constexpr double desktopReturnDuration = 0.3;
constexpr double changeDelay = 0.5;
constexpr double changeDuration = 0.28;

lightmorph::Transform3D scaled(double scale, double angle = 0) {
    lightmorph::Transform3D transform;
    transform.m11 = scale * std::cos(angle);
    transform.m12 = scale * std::sin(angle);
    transform.m21 = -transform.m12;
    transform.m22 = transform.m11;
    return transform;
}

// How much what is `from` grows to fit what is `to`. Rows of one list keep their scale.
double fit(lightmorph::Size from, lightmorph::Size to) {
    const double horizontal = to.width / from.width;
    return std::abs(horizontal - 1) < 0.01 ? 1 : std::min(horizontal, to.height / from.height);
}

// At the corner of the first item, as wide as it is.
lightmorph::Point badgeCenter(double width) {
    return {width - 4, 4};
}
} // namespace

class DragPreviewView::RoundedView final : public View {
    public:
    static std::shared_ptr<RoundedView> create(lightmorph::Size size, double radius) {
        auto view = std::make_shared<RoundedView>();
        view->setFrame({0, 0, size.width, size.height});
        view->setRadius(radius);
        return view;
    }

    void setRadius(double radius) {
        setAnimatableData({radius});
    }

    protected:
    void animatableDataDidChange() override {
        const double radius = std::max(0.0, animatableData().front());
        layer()->setCornerRadius(radius);
        layer()->setClipToBounds(radius > 0);
    }
};

std::shared_ptr<DragPreviewView> DragPreviewView::create(
    const std::shared_ptr<Window> &window,
    const std::vector<TargetedPreview> &previews,
    lightmorph::Point location
) {
    std::shared_ptr<DragPreviewView> view(new DragPreviewView());
    view->layer()->setName("DragPreview");
    view->setUserInteractionEnabled(false);
    view->start_ = location;
    view->desktop_ = window->traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Mac;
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
    const auto &shadowPath = preview.parameters().shadowPath;
    const bool castsShadow = !shadowPath || !shadowPath->empty();
    if (desktop_) {
        item.liftedAlpha = castsShadow ? desktopAlpha : 1;
    } else {
        item.liftedScale = 1 + std::min(0.1, liftGrowth / std::max(size.width, size.height));
    }
    item.center = *center;
    item.platter = std::make_shared<View>();
    item.platter->setBounds({0, 0, size.width, size.height});
    item.platter->setCenter(*center);
    item.shadow = makeShadow(size);
    item.shadow->setAlpha(0);
    item.shadow->setHidden(!castsShadow);
    const double radius = desktop_ ? 0 : preview.parameters().liftedCornerRadius;
    item.content = RoundedView::create(size, 0);
    const auto &visible = preview.parameters().visiblePath;
    if (visible) {
        const auto box = visible->boundingBox().value_or(lightmorph::Rect{});
        item.shadow->setCenter({size.width / 2 - box.origin.x, size.height / 2 - box.origin.y});
        item.shadow->layer()->setShadowPath(visible->data());
    } else {
        item.shadow->layer()->setShadowPathIsBounds(true);
        item.shadow->layer()->setCornerRadii(
            radius > 0 ? lightmorph::CornerRadii{radius, radius, radius, radius}
                       : source->layer()->cornerRadii()
        );
    }
    // With the content, which is not clipped on the desktop, goes its shadow when something else is seen.
    (desktop_ ? std::static_pointer_cast<View>(item.content) : item.platter)->addSubview(item.shadow);
    if (const auto &color = preview.parameters().backgroundColor) {
        std::shared_ptr<View> background;
        if (visible) {
            background = ShapeView::create(
                Shape::custom(
                    "DragPreview", [path = *visible](lightmorph::Rect, const auto &) { return path; }
                ),
                *color
            );
            background->setBounds({0, 0, size.width, size.height});
            background->setCenter(item.shadow->center());
        } else {
            background = std::make_shared<View>();
            background->setFrame({0, 0, size.width, size.height});
            background->layer()->setCornerRadii(source->layer()->cornerRadii());
            background->setBackgroundColor(*color);
        }
        item.content->addSubview(background);
    }
    item.platter->addSubview(item.content);
    if (preview.sourceViewIsInViewHierarchy()) {
        item.portal = std::make_shared<PointerEffectPlatterView>(preview);
        item.portal->setUp();
        item.content->addSubview(item.portal);
    } else {
        item.content->addSubview(source);
        source->setFrame({0, 0, size.width, size.height});
    }
    // The first one is on top.
    insertSubview(item.platter, 0);
    items_.push_back(std::move(item));
}

std::shared_ptr<View> DragPreviewView::makeShadow(lightmorph::Size size) const {
    auto shadow = std::make_shared<View>();
    shadow->setFrame({0, 0, size.width, size.height});
    shadow->layer()->setShadowColor({0, 0, 0, 1});
    shadow->layer()->setShadowRadius(desktop_ ? desktopShadowRadius : shadowRadius);
    shadow->layer()->setShadowOffset({0, desktop_ ? desktopShadowOffset : shadowRadius / 2});
    shadow->layer()->setShadowOpacity(shadowOpacity);
    return shadow;
}

std::optional<lightmorph::Point> DragPreviewView::centerOf(const PreviewTarget &target) const {
    const auto container = target.container.lock();
    const auto owner = superview();
    const auto point =
        container && owner ? container->convertPointToView(target.center, owner) : std::nullopt;
    return point ? std::optional(lightmorph::Point{point->x - translation_.x, point->y - translation_.y})
                 : std::nullopt;
}

void DragPreviewView::lift() {
    const auto changes = [this] {
        for (const auto &item : items_) {
            item.platter->setTransform(scaled(item.liftedScale));
            item.platter->setAlpha(item.liftedAlpha);
            item.shadow->setAlpha(1);
            item.content->setRadius(desktop_ ? 0 : item.preview.parameters().liftedCornerRadius);
        }
    };
    if (desktop_) {
        View::performWithoutAnimation(changes);
    } else {
        View::animateSpring(liftDuration, liftBounce, 0, 0, {}, changes);
    }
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
            item.platter->setAlpha(index < pileSize ? item.liftedAlpha : 0);
        }
    });
}

void DragPreviewView::follow(lightmorph::Point location) {
    translation_ = {location.x - start_.x, location.y - start_.y};
    View::performWithoutAnimation([this] {
        setTransform(lightmorph::Transform3D::translation(translation_.x, translation_.y));
    });
}

void DragPreviewView::setViews(Views views) {
    if (!desktop_) {
        return;
    }
    if (std::ranges::any_of(items_, [](const auto &item) { return item.change != nullptr; })) {
        show({});
    }
    views_ = std::move(views);
    due_.reset();
    if (views_) {
        due_ = 0;
        setNeedsAnimationUpdate();
    }
}

void DragPreviewView::show(const std::vector<std::shared_ptr<View>> &views) {
    auto gone = std::make_shared<std::vector<std::shared_ptr<View>>>();
    View::animate(
        changeDuration,
        [&] {
            for (size_t index = 0; index < items_.size(); ++index) {
                gone->push_back(change(items_[index], index < views.size() ? views[index] : nullptr));
            }
        },
        [gone](bool) {
            for (const auto &view : *gone) {
                if (view) {
                    view->removeFromSuperview();
                }
            }
        }
    );
}

bool DragPreviewView::advanceAnimations(double timestamp) {
    if (due_ && std::isfinite(timestamp)) {
        // The first frame only starts the clock.
        if (*due_ == 0) {
            due_ = timestamp + changeDelay;
        }
        if (timestamp >= *due_) {
            due_.reset();
            show(std::exchange(views_, nullptr)());
        }
    }
    return due_.has_value();
}

std::shared_ptr<View> DragPreviewView::change(Item &item, const std::shared_ptr<View> &view) {
    const auto before = item.platter->bounds().size;
    const auto lifted = item.preview.size();
    const auto size = view ? view->bounds().size : lifted;
    if ((!view && !item.change) || size.width <= 0 || size.height <= 0) {
        return nullptr;
    }
    const auto previous = std::exchange(item.change, nullptr);
    const bool isBare = view && view->backgroundColor().components(traitCollection()).alpha == 0;
    if (view) {
        View::performWithoutAnimation([&] {
            item.change = std::make_shared<View>();
            item.change->setBounds({0, 0, size.width, size.height});
            item.change->setCenter({before.width / 2, before.height / 2});
            item.change->setTransform(scaled(fit(size, before)));
            item.change->setAlpha(0);
            if (!isBare) {
                const auto shadow = makeShadow(size);
                shadow->layer()->setShadowPathIsBounds(true);
                shadow->layer()->setCornerRadii(view->layer()->cornerRadii());
                item.change->addSubview(shadow);
            }
            item.change->addSubview(view);
            view->setFrame({0, 0, size.width, size.height});
            item.platter->insertSubview(item.change, 1);
        });
        item.change->setTransform({});
        item.change->setAlpha(1);
    }
    // Under the pointer stays the same part of it.
    item.platter->setBounds({0, 0, size.width, size.height});
    item.platter->setCenter(
        {start_.x + (item.center.x - start_.x) * size.width / lifted.width,
         start_.y + (item.center.y - start_.y) * size.height / lifted.height}
    );
    item.platter->setAlpha(view ? (isBare ? 1 : desktopAlpha) : item.liftedAlpha);
    if (badge_ && &item == &items_.front()) {
        badge_->setCenter(badgeCenter(size.width));
    }
    const lightmorph::Point middle{size.width / 2, size.height / 2};
    if (item.change) {
        item.change->setCenter(middle);
    }
    for (const auto &part : {std::static_pointer_cast<View>(item.content), previous}) {
        if (part) {
            const bool shows = !view && part != previous;
            part->setCenter(middle);
            part->setTransform(scaled(shows ? 1 : fit(part->bounds().size, size)));
            part->setAlpha(shows ? 1 : 0);
        }
    }
    return previous;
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
            symbol_->setContentGravity(lightmorph::ContentGravity::Center);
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
            badge_->setCenter(badgeCenter(items_.front().platter->bounds().size.width));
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
    remove(std::move(completion), true, [this] {
        for (auto &item : items_) {
            change(item, nullptr);
            // What it came from may be gone.
            const auto center = centerOf(item.preview.target());
            if (center) {
                item.platter->setCenter(*center);
            }
            item.platter->setTransform({});
            item.platter->setAlpha(center ? 1 : 0);
            item.shadow->setAlpha(0);
            item.content->setRadius(0);
        }
    });
}

void DragPreviewView::dropInto(
    const std::vector<std::optional<TargetedPreview>> &places, std::function<void()> completion
) {
    // What appears where each one goes. It comes from under it, no larger than it is, and takes its place.
    std::vector<std::shared_ptr<RoundedView>> arrivals(items_.size());
    View::performWithoutAnimation([&] {
        for (size_t index = 0; index < items_.size(); ++index) {
            const auto &item = items_[index];
            const auto place = index < places.size() ? places[index] : std::nullopt;
            if (item.portal && place && place->view() == item.source) {
                item.portal->setHidesSource(true);
            } else if (place && place->sourceViewIsInViewHierarchy()) {
                const double scale = fit(place->size(), item.platter->bounds().size);
                const auto arrival = RoundedView::create(
                    place->size(), desktop_ ? 0 : item.preview.parameters().liftedCornerRadius / scale
                );
                arrival->setCenter(item.platter->center());
                arrival->setTransform(scaled(item.liftedScale * scale));
                const auto portal = std::make_shared<PointerEffectPlatterView>(*place);
                portal->setUp();
                portal->setMatchesSourceOpacity(false);
                arrival->addSubview(portal);
                insertSubview(arrival, 0);
                arrivals[index] = arrival;
            }
            // A layer that is in no window is not drawn by others.
            if (item.portal && !item.preview.sourceViewIsInViewHierarchy() && !item.source->superview()) {
                item.portal->removeFromSuperview();
                item.content->addSubview(item.source);
                const auto size = item.platter->bounds().size;
                item.source->setFrame({0, 0, size.width, size.height});
            }
        }
    });
    remove(std::move(completion), false, [&] {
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
            if (const auto &arrival = arrivals[index]) {
                arrival->setCenter(*center);
                arrival->setTransform({});
                arrival->setRadius(0);
            }
            if (place->view() != item.source) {
                item.platter->setAlpha(0);
            }
            item.content->setRadius(0);
            item.platter->setCenter(*center);
            if (place->view() == item.source) {
                item.platter->setAlpha(1);
            }
            item.platter->setTransform(
                scaled(fit(item.platter->bounds().size, place->sizeRespectingTransforms(place->size())))
            );
        }
    });
}

void DragPreviewView::remove(
    std::function<void()> completion, bool returns, const std::function<void()> &animations
) {
    due_.reset();
    const auto changes = [&] {
        animations();
        if (badge_) {
            badge_->setAlpha(0);
            badge_->setTransform(scaled(0.2));
        }
    };
    const auto lifetime = std::static_pointer_cast<DragPreviewView>(shared_from_this());
    const auto finish = [lifetime, completion = std::move(completion)](bool) {
        lifetime->removeFromSuperview();
        completion();
    };
    if (desktop_ && returns) {
        View::animate(desktopReturnDuration, 0, AnimationCurve::EaseOut, changes, finish);
    } else {
        View::animateSpring(settleDuration, 0, 0, 0, {}, changes, finish);
    }
}
} // namespace morphglass::detail
