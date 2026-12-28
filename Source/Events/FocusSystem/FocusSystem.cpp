//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Events/FocusSystem/FocusSystem.h"
#include "Source/Application/Internal/TelevisionMeasures.h"
#include "Source/Events/FocusSystem/Internal/FocusLift.h"
#include "Source/Events/FocusSystem/Internal/ReadingOrder.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Text/TextInput/TextInput.h"
#include "Morphglass/Views/CollectionView/CollectionView.h"
#include "Morphglass/Views/CollectionView/CollectionViewCell.h"
#include "Path/Path.h"
#include "Scene/ShapeLayer.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>

namespace morphglass {
namespace {
constexpr double ringWidth = 3;
// On the desktop it covers the edge, half of it on each side.
constexpr double macRingWidth = 4;
constexpr double macRingAlpha = 0.5;
constexpr double macControlRingOutset = 1;
constexpr double scrollMargin = 12;
// Measured in tvOS 26: what has the focus stays this far from the safe area of what scrolls.
constexpr lightmorph::Size televisionScrollMargins{80, 120};
// How much two views may share of an axis and still be one after the other.
constexpr double overlap = 4;

std::optional<lightmorph::Rect> frameInWindow(const View &view, const Window &window) {
    // By its middle, which stays when it grows with the focus.
    const auto bounds = view.bounds();
    const auto target = std::static_pointer_cast<const View>(window.shared_from_this());
    const auto middle = view.convertPointToView(
        {bounds.origin.x + bounds.size.width / 2, bounds.origin.y + bounds.size.height / 2},
        std::const_pointer_cast<View>(target)
    );
    if (!middle) {
        return std::nullopt;
    }
    return lightmorph::Rect{
        middle->x - bounds.size.width / 2,
        middle->y - bounds.size.height / 2,
        bounds.size.width,
        bounds.size.height
    };
}

bool isReachable(const View &view) {
    return !view.isHidden() && view.alpha() >= 0.01 && view.isUserInteractionEnabled();
}

bool isReachableWithAncestors(std::shared_ptr<View> view) {
    for (; view; view = view->superview()) {
        if (!isReachable(*view)) {
            return false;
        }
    }
    return true;
}

bool isTextInput(const std::shared_ptr<View> &view) {
    return std::dynamic_pointer_cast<TextInput>(view) != nullptr;
}

// `owner` is the list that the view is in.
void collect(
    const std::shared_ptr<View> &view,
    std::vector<std::shared_ptr<View>> &result,
    bool television,
    const std::shared_ptr<CollectionView> &owner = nullptr
) {
    const auto list = std::dynamic_pointer_cast<CollectionView>(view);
    if (!list && (view->canBecomeFocused() || (isTextInput(view) && view->canBecomeFirstResponder()))) {
        result.push_back(view);
        return;
    }
    if (list && !television) {
        // The rows are one stop, which the arrows go through. On a television they go to the one on that
        // side.
        if (const auto cell = list->preferredFocusedCell()) {
            result.push_back(cell);
        }
    }
    const auto &rows = list ? list : owner;
    for (const auto &subview : detail::inReadingOrder(*view, &isReachable)) {
        const auto cell = rows ? std::dynamic_pointer_cast<CollectionViewCell>(subview) : nullptr;
        const auto indexPath = cell && television ? rows->indexPathForCell(cell) : std::nullopt;
        if (cell && !(indexPath && rows->canFocusItem(*indexPath))) {
            for (const auto &content : detail::inReadingOrder(*cell, &isReachable)) {
                collect(content, result, television);
            }
        } else {
            collect(subview, result, television, rows);
        }
    }
}
} // namespace

void detail::scrollToVisible(const std::shared_ptr<View> &view) {
    for (auto parent = view->superview(); parent; parent = parent->superview()) {
        const auto scrollView = std::dynamic_pointer_cast<ScrollView>(parent);
        const auto origin =
            scrollView ? view->convertPointToView(view->bounds().origin, scrollView) : std::nullopt;
        if (origin) {
            const auto size = view->bounds().size;
            const auto visible = scrollView->bounds().size;
            const auto inset = scrollView->adjustedContentInset();
            const bool television = detail::isTelevision(view->traitCollection());
            // As much as there is for it on both of its sides.
            const double x = television ? std::clamp(
                                              (visible.width - inset.left_ - inset.right_ - size.width) / 2,
                                              0.0,
                                              televisionScrollMargins.width
                                          )
                                        : 0;
            const double y = television ? std::clamp(
                                              (visible.height - inset.top_ - inset.bottom_ - size.height) / 2,
                                              0.0,
                                              televisionScrollMargins.height
                                          )
                                        : scrollMargin;
            scrollView->scrollRectToVisible(
                {origin->x - x, origin->y - y, size.width + 2 * x, size.height + 2 * y}, true
            );
        }
    }
}

// That of the desktop is brighter than the color of the app in the dark, and darker in the light.
Color macRingColor(const Color &tint, const TraitCollection &traits) {
    if (tint != Color::tintColor() && tint != Color::systemBlue()) {
        return tint;
    }
    const bool dark = traits.userInterfaceStyle == UserInterfaceStyle::Dark;
    if (traits.accessibilityContrast == AccessibilityContrast::High) {
        return dark ? Color(70 / 255.0f, 154 / 255.0f, 245 / 255.0f) : Color(0, 34 / 255.0f, 175 / 255.0f);
    }
    return dark ? Color(26 / 255.0f, 169 / 255.0f, 1, 1) : Color(0, 103 / 255.0f, 244 / 255.0f, 1);
}

// A private view of the focused one, so that it moves along.
class FocusSystem::Ring final : public View {
    public:
    void show(const std::shared_ptr<View> &view, FocusEffect effect) {
        setUserInteractionEnabled(false);
        shape_ = std::make_shared<lightmorph::ShapeLayer>();
        shape_->setFillColor({0, 0, 0, 0});
        layer()->addSublayer(shape_);
        host_ = view;
        const auto part = std::exchange(effect.part, nullptr);
        effect_ = effect;
        (part ? part : view)->addPrivateSubview(std::static_pointer_cast<View>(shared_from_this()));
        updateShape();
        setAlpha(0);
        View::animate(0.15, 0, {}, [this] { setAlpha(1); });
    }

    protected:
    void updatePrivateSubviewGeometry(lightmorph::Rect bounds) override {
        View::updatePrivateSubviewGeometry(bounds);
        if (const auto host = host_.lock()) {
            if (const auto effect = host->focusEffect()) {
                effect_ = {effect->rect, effect->cornerRadius, nullptr};
            }
        }
        updateShape();
    }

    // It goes outside of the view's shape.
    void updatePrivateSubviewClipping(const std::shared_ptr<lightmorph::Layer> &) override {}

    void traitCollectionDidChange(const TraitCollection &previous) override {
        View::traitCollectionDidChange(previous);
        updateShape();
    }

    private:
    void updateShape() {
        if (!shape_) {
            return;
        }
        const auto rect = effect_.rect;
        const bool mac = traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Mac;
        const double width = mac ? macRingWidth : ringWidth;
        // How far its middle is from the view.
        const double outset = !mac ? width / 2 : isTextInput(host_.lock()) ? 0 : macControlRingOutset;
        shape_->setStroke(lightmorph::path::StrokeStyle{.width = width});
        // A layer draws nothing outside of its bounds.
        const double room = outset + width / 2;
        const lightmorph::Size size{rect.size.width + 2 * room, rect.size.height + 2 * room};
        shape_->setBounds({0, 0, size.width, size.height});
        shape_->setPosition({rect.origin.x + rect.size.width / 2, rect.origin.y + rect.size.height / 2});
        const double radius = std::min({effect_.cornerRadius, rect.size.width / 2, rect.size.height / 2});
        shape_->setPath(
            lightmorph::Path::roundedRectangle(
                {width / 2, width / 2, rect.size.width + 2 * outset, rect.size.height + 2 * outset},
                radius + outset
            )
                .data()
        );
        // The app's color, which a bar's buttons do not have.
        const auto owner = window();
        const auto tint = owner ? owner->tintColor() : tintColor();
        auto color = (mac ? macRingColor(tint, traitCollection()) : tint).components(traitCollection());
        if (mac && traitCollection().accessibilityContrast != AccessibilityContrast::High) {
            color.alpha *= macRingAlpha;
        }
        shape_->setStrokeColor(color);
    }

    std::shared_ptr<lightmorph::ShapeLayer> shape_;
    std::weak_ptr<View> host_;
    FocusEffect effect_;
};

std::shared_ptr<View> FocusSystem::focusedView() const {
    if (const auto field = std::dynamic_pointer_cast<View>(window_.firstResponder());
        field && isTextInput(field)) {
        return field;
    }
    const auto view = focused_.lock();
    if (!view || view->window().get() != &window_ || !canHoldFocus(*view)) {
        return nullptr;
    }
    return isReachableWithAncestors(view) ? view : nullptr;
}

bool FocusSystem::focus(const std::shared_ptr<View> &view) {
    if (view && view == focusedView()) {
        return true;
    }
    if (!view) {
        if (!isTelevision()) {
            setFocused(nullptr);
        }
        return true;
    }
    if (view->window().get() != &window_) {
        return false;
    }
    // A remote goes over a field, and presses it to write.
    if (isTextInput(view) && !isTelevision()) {
        if (!view->becomeFirstResponder()) {
            return false;
        }
        detail::scrollToVisible(view);
        return true;
    }
    if (!canHoldFocus(*view)) {
        return false;
    }
    const auto field = std::dynamic_pointer_cast<View>(window_.firstResponder());
    if (field && isTextInput(field) && !field->resignFirstResponder()) {
        return false;
    }
    setFocused(view);
    detail::scrollToVisible(view);
    return true;
}

void FocusSystem::removeFocus(const View &view) {
    if (focused_.lock().get() == &view) {
        // It is about to show something else.
        if (const auto lift = std::exchange(lift_, nullptr)) {
            lift->end(false);
        }
        setFocused(nullptr);
    }
}

void FocusSystem::firstResponderDidChange(const std::shared_ptr<View> &view) {
    if (const auto ring = std::exchange(fieldRing_, nullptr)) {
        ring->removeFromSuperview();
    }
    if (!isTextInput(view) || view->traitCollection().userInterfaceIdiom != UserInterfaceIdiom::Mac) {
        return;
    }
    if (const auto effect = view->focusEffect()) {
        fieldRing_ = std::make_shared<Ring>();
        fieldRing_->show(view, *effect);
    }
}

void FocusSystem::setFocused(const std::shared_ptr<View> &view) {
    const auto previous = focused_.lock();
    if (const auto ring = std::exchange(ring_, nullptr)) {
        ring->removeFromSuperview();
    }
    if (view != previous) {
        last_ = previous;
        focused_ = view;
        if (view && isTelevision()) {
            std::erase_if(history_, [&](const auto &entry) {
                return entry.expired() || entry.lock() == view;
            });
            history_.push_back(view);
        }
        if (previous) {
            previous->focusDidChange(false);
        }
        if (view) {
            view->focusDidChange(true);
        }
    }
    if (isTelevision() || lift_) {
        if (lift_ && lift_->owner() != view) {
            std::exchange(lift_, nullptr)->end(true);
        }
        if (view && focused_.lock() == view && isTelevision()) {
            lift_ = detail::FocusLift::begin(view);
        }
        return;
    }
    if (const auto effect = view && focused_.lock() == view ? view->focusEffect() : std::nullopt) {
        ring_ = std::make_shared<Ring>();
        ring_->show(view, *effect);
    }
}

void FocusSystem::setPressed(bool pressed) {
    if (lift_) {
        lift_->setPressed(pressed);
    }
}

std::shared_ptr<View> FocusSystem::scope() const {
    auto scope = std::static_pointer_cast<View>(window_.shared_from_this());
    auto top = window_.rootViewController();
    while (top && top->presentedViewController()) {
        top = top->presentedViewController();
        scope = top->view();
    }
    return scope;
}

std::vector<std::shared_ptr<View>> FocusSystem::candidates() const {
    std::vector<std::shared_ptr<View>> result;
    collect(scope(), result, isTelevision());
    return result;
}

bool FocusSystem::isTelevision() const {
    return window_.traitCollection().userInterfaceIdiom == UserInterfaceIdiom::TV;
}

bool FocusSystem::canHoldFocus(const View &view) const {
    return view.canBecomeFocused() ||
           (isTelevision() && dynamic_cast<const TextInput *>(&view) && view.canBecomeFirstResponder());
}

bool FocusSystem::responderTakesKeys() const {
    const auto responder = std::dynamic_pointer_cast<View>(window_.firstResponder());
    return responder && !isTextInput(responder) && responder->superview().get() == &window_;
}

void FocusSystem::updateFocusIfNeeded() {
    if (!isTelevision() || !window_.isKeyWindow() || responderTakesKeys()) {
        return;
    }
    const auto front = detail::frontController(window_.window());
    const auto before = front_.lock();
    const auto inside = scope();
    const auto isIn = [](const std::shared_ptr<View> &view, const std::shared_ptr<View> &container) {
        return view == container || view->isDescendantOfView(container);
    };
    const auto current = focusedView();
    // The bars keep it while the page under them changes.
    const bool left = front != before && before && before->isViewLoaded() && current &&
                      isIn(current, before->view()) && !(front && isIn(current, front->view()));
    if (current && !left && isIn(current, inside)) {
        front_ = front;
        lastFrame_ = frameInWindow(*current, window_);
        return;
    }
    const auto views = candidates();
    const auto page = front && front->isViewLoaded() ? front->view() : inside;
    // A page on its way in takes nothing yet.
    if (views.empty() || !isReachableWithAncestors(page)) {
        return;
    }
    std::shared_ptr<View> chosen = front && front != before ? front->preferredFocusedView() : nullptr;
    if (chosen && std::ranges::find(views, chosen) == views.end()) {
        std::vector<std::shared_ptr<View>> within;
        collect(chosen, within, true);
        chosen = within.empty() ? nullptr : within.front();
    }
    std::erase_if(history_, [](const auto &entry) { return entry.expired(); });
    const auto isFree = [&](const std::shared_ptr<View> &view) {
        return isIn(view, page) && std::ranges::find(views, view) != views.end();
    };
    if (!chosen && front != before) {
        for (auto entry = history_.rbegin(); entry != history_.rend() && !chosen; ++entry) {
            const auto view = entry->lock();
            chosen = view && isFree(view) ? view : nullptr;
        }
    }
    if (!chosen && front == before && lastFrame_) {
        // What had it is gone: the closest one to it.
        const auto distance = [&](const std::shared_ptr<View> &view) {
            const auto frame = frameInWindow(*view, window_);
            return frame ? std::hypot(
                               frame->origin.x + frame->size.width / 2 - lastFrame_->origin.x -
                                   lastFrame_->size.width / 2,
                               frame->origin.y + frame->size.height / 2 - lastFrame_->origin.y -
                                   lastFrame_->size.height / 2
                           )
                         : std::numeric_limits<double>::infinity();
        };
        chosen = *std::ranges::min_element(views, {}, distance);
    }
    if (!chosen) {
        const auto first = std::ranges::find_if(views, isFree);
        chosen = first == views.end() ? views.front() : *first;
    }
    front_ = front;
    focus(chosen);
}

bool FocusSystem::moveFocus(FocusHeading heading) {
    if (responderTakesKeys()) {
        return false;
    }
    const auto views = candidates();
    const auto current = focusedView();
    if (heading == FocusHeading::Next || heading == FocusHeading::Previous) {
        const bool backwards = heading == FocusHeading::Previous;
        // Alone, it leaves the key to the host, which can move to what is outside the scene.
        if (views.empty() || (views.size() == 1 && views.front() == current)) {
            return false;
        }
        const auto from = current ? current : last_.lock();
        const auto found = std::ranges::find(views, from);
        size_t index = backwards ? views.size() - 1 : 0;
        if (found != views.end()) {
            index = (static_cast<size_t>(found - views.begin()) + (backwards ? views.size() - 1 : 1)) %
                    views.size();
        }
        return focus(views[index]);
    }
    const auto from = current ? frameInWindow(*current, window_) : std::nullopt;
    if (!from) {
        return false;
    }
    const bool horizontal = heading == FocusHeading::Left || heading == FocusHeading::Right;
    const double sign = heading == FocusHeading::Right || heading == FocusHeading::Down ? 1 : -1;
    std::shared_ptr<View> best;
    double bestDistance = std::numeric_limits<double>::infinity();
    for (const auto &view : views) {
        const auto frame = view == current ? std::nullopt : frameInWindow(*view, window_);
        if (!frame) {
            continue;
        }
        const double dx = frame->origin.x + frame->size.width / 2 - from->origin.x - from->size.width / 2;
        const double dy = frame->origin.y + frame->size.height / 2 - from->origin.y - from->size.height / 2;
        const double along = sign * (horizontal ? dx : dy);
        const double halves =
            (horizontal ? frame->size.width + from->size.width : frame->size.height + from->size.height) / 2;
        const double sideHalves =
            (horizontal ? frame->size.height + from->size.height : frame->size.width + from->size.width) / 2;
        if (along < halves - overlap) {
            continue;
        }
        // What is straight ahead comes before what is closer, but to a side.
        const double aside = std::max(0.0, std::abs(horizontal ? dy : dx) - sideHalves);
        // On a television the way up or down does not lead to another column of a split view.
        if (aside > 0 && !horizontal && isTelevision() &&
            view->traitCollection().splitViewControllerContext !=
                current->traitCollection().splitViewControllerContext) {
            continue;
        }
        const double distance = std::max(0.0, along - halves) + 3 * aside;
        if (distance < bestDistance) {
            bestDistance = distance;
            best = view;
        }
    }
    return best && focus(best);
}
} // namespace morphglass
