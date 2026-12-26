//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Events/FocusSystem/FocusSystem.h"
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
// How much two views may share of an axis and still be one after the other.
constexpr double overlap = 4;

std::optional<lightmorph::Rect> frameInWindow(const View &view, const Window &window) {
    const auto bounds = view.bounds();
    const auto target = std::static_pointer_cast<const View>(window.shared_from_this());
    const auto origin = view.convertPointToView(bounds.origin, std::const_pointer_cast<View>(target));
    if (!origin) {
        return std::nullopt;
    }
    return lightmorph::Rect{origin->x, origin->y, bounds.size.width, bounds.size.height};
}

bool isReachable(const View &view) {
    return !view.isHidden() && view.alpha() >= 0.01 && view.isUserInteractionEnabled();
}

bool isTextInput(const std::shared_ptr<View> &view) {
    return std::dynamic_pointer_cast<TextInput>(view) != nullptr;
}

// In rows from the top, and within a row from the leading edge. Two views share a row if half of the lower
// one is beside the other.
std::vector<std::shared_ptr<View>> inReadingOrder(const View &parent) {
    struct Placed {
        std::shared_ptr<View> view;
        double top;
        double bottom;
        double leading;
        size_t row = 0;
    };

    const bool rtl =
        parent.effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    std::vector<Placed> placed;
    for (const auto &view : parent.subviews()) {
        if (isReachable(*view)) {
            // Without what bars and sidebars cover of a page that goes under them.
            const auto size = view->bounds().size;
            const auto safe = view->safeAreaInsets();
            const auto center = view->center();
            const double left = center.x - size.width / 2 + safe.left;
            const double right = center.x + size.width / 2 - safe.right;
            placed.push_back(
                {view,
                 center.y - size.height / 2 + safe.top,
                 center.y + size.height / 2 - safe.bottom,
                 rtl ? -right : left}
            );
        }
    }
    // A bar before the page that begins with it.
    std::ranges::stable_sort(placed, [](const Placed &a, const Placed &b) {
        return a.top != b.top ? a.top < b.top : a.bottom < b.bottom;
    });
    size_t first = 0;
    for (size_t index = 1; index < placed.size(); ++index) {
        const auto &start = placed[first];
        auto &current = placed[index];
        const double beside = std::min(start.bottom, current.bottom) - current.top;
        const double lower = std::min(start.bottom - start.top, current.bottom - current.top);
        const bool below = beside <= 0 || beside < lower / 2;
        current.row = start.row + (below ? 1 : 0);
        if (below) {
            first = index;
        }
    }
    std::ranges::stable_sort(placed, [](const Placed &a, const Placed &b) {
        return a.row != b.row ? a.row < b.row : a.leading < b.leading;
    });
    std::vector<std::shared_ptr<View>> result;
    std::ranges::transform(placed, std::back_inserter(result), &Placed::view);
    return result;
}

void collect(const std::shared_ptr<View> &view, std::vector<std::shared_ptr<View>> &result) {
    const auto list = std::dynamic_pointer_cast<CollectionView>(view);
    if (!list && (view->canBecomeFocused() || (isTextInput(view) && view->canBecomeFirstResponder()))) {
        result.push_back(view);
        return;
    }
    if (list) {
        // The rows are one stop, which the arrows go through.
        if (const auto cell = list->preferredFocusedCell()) {
            result.push_back(cell);
        }
    }
    for (const auto &subview : inReadingOrder(*view)) {
        if (const auto cell = std::dynamic_pointer_cast<CollectionViewCell>(subview); cell && list) {
            for (const auto &content : inReadingOrder(*cell)) {
                collect(content, result);
            }
        } else {
            collect(subview, result);
        }
    }
}

void scrollToVisible(const std::shared_ptr<View> &view) {
    for (auto parent = view->superview(); parent; parent = parent->superview()) {
        const auto scrollView = std::dynamic_pointer_cast<ScrollView>(parent);
        const auto origin =
            scrollView ? view->convertPointToView(view->bounds().origin, scrollView) : std::nullopt;
        if (origin) {
            const auto size = view->bounds().size;
            scrollView->scrollRectToVisible(
                {origin->x, origin->y - scrollMargin, size.width, size.height + 2 * scrollMargin}, true
            );
        }
    }
}
} // namespace

// That of the desktop is brighter than the color of the app in the dark, and darker in the light.
Color macRingColor(const Color &tint, const TraitCollection &traits) {
    if (tint != Color::tintColor() && tint != Color::systemBlue()) {
        return tint;
    }
    return traits.userInterfaceStyle == UserInterfaceStyle::Dark ? Color(26 / 255.0f, 169 / 255.0f, 1, 1)
                                                                 : Color(0, 103 / 255.0f, 244 / 255.0f, 1);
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
        if (mac) {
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
    if (!view || view->window().get() != &window_ || !view->canBecomeFocused()) {
        return nullptr;
    }
    for (std::shared_ptr<View> current = view; current; current = current->superview()) {
        if (!isReachable(*current)) {
            return nullptr;
        }
    }
    return view;
}

bool FocusSystem::focus(const std::shared_ptr<View> &view) {
    if (view && view == focusedView()) {
        return true;
    }
    if (!view) {
        setFocused(nullptr);
        return true;
    }
    if (view->window().get() != &window_) {
        return false;
    }
    if (isTextInput(view)) {
        if (!view->becomeFirstResponder()) {
            return false;
        }
        scrollToVisible(view);
        return true;
    }
    if (!view->canBecomeFocused()) {
        return false;
    }
    const auto field = std::dynamic_pointer_cast<View>(window_.firstResponder());
    if (field && isTextInput(field) && !field->resignFirstResponder()) {
        return false;
    }
    setFocused(view);
    scrollToVisible(view);
    return true;
}

void FocusSystem::removeFocus(const View &view) {
    if (focused_.lock().get() == &view) {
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
        if (previous) {
            previous->focusDidChange(false);
        }
        if (view) {
            view->focusDidChange(true);
        }
    }
    if (const auto effect = view && focused_.lock() == view ? view->focusEffect() : std::nullopt) {
        ring_ = std::make_shared<Ring>();
        ring_->show(view, *effect);
    }
}

std::vector<std::shared_ptr<View>> FocusSystem::candidates() const {
    // A presented controller covers what is beneath it.
    auto scope = std::static_pointer_cast<View>(window_.shared_from_this());
    auto top = window_.rootViewController();
    while (top && top->presentedViewController()) {
        top = top->presentedViewController();
        scope = top->view();
    }
    std::vector<std::shared_ptr<View>> result;
    collect(scope, result);
    return result;
}

bool FocusSystem::moveFocus(FocusHeading heading) {
    // A menu, or another view in front that takes the keys, has its own way through them.
    if (const auto responder = std::dynamic_pointer_cast<View>(window_.firstResponder());
        responder && !isTextInput(responder) && responder->superview().get() == &window_) {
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
        const double distance = std::max(0.0, along - halves) + 3 * aside;
        if (distance < bestDistance) {
            bestDistance = distance;
            best = view;
        }
    }
    return best && focus(best);
}
} // namespace morphglass
