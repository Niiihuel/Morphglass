//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Interactions/TextLoupeSession/TextLoupeSession.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "UiUi/Animation/ViewAnimation/ViewAnimation.h"
#include "UiUi/Application/Window.h"
#include "UiUi/Views/VisualEffectView/VisualEffectView.h"
#include "UiUi/VisualEffects/GlassEffect.h"
#include <algorithm>

namespace uiui {
namespace {
constexpr ipr::Size loupeSize{100, 50};
constexpr double rim = 3;
constexpr double magnification = 1.45;
// Between the loupe and what it looks at.
constexpr double distance = 14;
constexpr double windowMargin = 6;
constexpr double duration = 0.3;
constexpr double closedScale = 0.2;
constexpr double followDuration = 0.15;

// Within the safe area, and under the line when it does not fit above.
ipr::Point centerBeside(const Window &window, const ipr::Rect &target) {
    const auto bounds = window.bounds();
    const auto safe = window.safeAreaInsets();
    const double left = safe.left + windowMargin + loupeSize.width / 2;
    const double right = bounds.size.width - safe.right - windowMargin - loupeSize.width / 2;
    const double top = safe.top + windowMargin + loupeSize.height / 2;
    const double bottom = bounds.size.height - safe.bottom - windowMargin - loupeSize.height / 2;
    const double above = target.origin.y - distance - loupeSize.height / 2;
    const double below = target.origin.y + target.size.height + distance + loupeSize.height / 2;
    return {
        std::clamp(target.origin.x + target.size.width / 2, left, std::max(left, right)),
        std::clamp(above < top ? below : above, top, std::max(top, bottom))
    };
}
} // namespace

std::shared_ptr<TextLoupeSession>
TextLoupeSession::begin(ipr::Point point, const std::shared_ptr<View> &view) {
    const auto window = view ? view->window() : nullptr;
    if (!window) {
        return nullptr;
    }
    const std::shared_ptr<TextLoupeSession> session(new TextLoupeSession);
    session->view_ = view;
    session->loupe_ =
        std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(GlassEffectStyle::Regular));
    const auto &loupe = session->loupe_;
    loupe->layer()->setName("TextLoupe");
    loupe->setContinuousCornerRadius(loupeSize.height / 2);
    loupe->setUserInteractionEnabled(false);
    loupe->setBounds({0, 0, loupeSize.width, loupeSize.height});
    const auto viewport = std::make_shared<View>();
    viewport->setFrame({rim, rim, loupeSize.width - 2 * rim, loupeSize.height - 2 * rim});
    viewport->setClipsToBounds(true);
    viewport->layer()->setCornerRadius(loupeSize.height / 2 - rim);
    viewport->setBackgroundColor(Color::systemBackground());
    loupe->contentView()->addSubview(viewport);
    // It shows the layers themselves, with the caret, the selection and what hides a secure text.
    session->portal_ = std::make_shared<ipr::PortalLayer>();
    session->portal_->setSourceLayer(view->layer());
    session->portal_->setTransform(ipr::Transform3D::scale(magnification, magnification));
    viewport->layer()->addSublayer(session->portal_);
    window->addSubview(loupe);
    View::performWithoutAnimation([&] { session->moveTo(point); });
    const auto place = loupe->center();
    View::performWithoutAnimation([&] {
        loupe->setCenter(session->focus_);
        loupe->setTransform(ipr::Transform3D::scale(closedScale, closedScale));
        loupe->setAlpha(0);
    });
    View::animateSpring(duration, 0, 0, 0, {}, [&] {
        loupe->setCenter(place);
        loupe->setTransform({});
        loupe->setAlpha(1);
    });
    return session;
}

TextLoupeSession::~TextLoupeSession() {
    invalidate();
}

void TextLoupeSession::moveTo(ipr::Point point, std::optional<ipr::Rect> caretRect, bool trackingCaret) {
    const auto view = view_.lock();
    const auto window = view ? view->window() : nullptr;
    if (!loupe_ || !window) {
        return;
    }
    ipr::Rect target{point.x, point.y, 0, 0};
    if (caretRect) {
        target = {
            trackingCaret ? caretRect->origin.x : point.x,
            caretRect->origin.y,
            trackingCaret ? caretRect->size.width : 0,
            caretRect->size.height
        };
    }
    const ipr::Point focus{target.origin.x + target.size.width / 2, target.origin.y + target.size.height / 2};
    const auto bounds = view->bounds();
    // A portal has its source in its middle.
    portal_->setBounds({0, 0, bounds.size.width, bounds.size.height});
    portal_->setPosition(
        {loupeSize.width / 2 - rim - magnification * (focus.x - bounds.origin.x - bounds.size.width / 2),
         loupeSize.height / 2 - rim - magnification * (focus.y - bounds.origin.y - bounds.size.height / 2)}
    );
    const auto origin = view->convertPointToView(target.origin, window).value_or(target.origin);
    focus_ = view->convertPointToView(focus, window).value_or(focus);
    const auto center = centerBeside(*window, {origin.x, origin.y, target.size.width, target.size.height});
    if (center != detail::ViewAnimationState::finalCenter(*loupe_)) {
        // A caret goes from letter to letter, and from line to line.
        View::animateSpring(followDuration, 0, 0, 0, {}, [&] { loupe_->setCenter(center); });
    }
}

void TextLoupeSession::invalidate() {
    const auto loupe = std::exchange(loupe_, nullptr);
    if (!loupe) {
        return;
    }
    View::animateSpring(
        duration,
        0,
        0,
        0,
        {},
        [&] {
            loupe->setCenter(focus_);
            loupe->setTransform(ipr::Transform3D::scale(closedScale, closedScale));
            loupe->setAlpha(0);
        },
        [loupe, portal = std::exchange(portal_, nullptr)](bool) {
            loupe->removeFromSuperview();
            portal->setSourceLayer(nullptr);
        }
    );
}
} // namespace uiui
