//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Interactions/TextLoupeSession/TextLoupeSession.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Source/Glass/GlassGroupView/GlassGroupView.h"
#include "Morphglass/Animation/ViewAnimation/ViewAnimation.h"
#include "Morphglass/Application/Window.h"
#include <algorithm>

namespace morphglass {
namespace {
// Measured in iOS 27.
constexpr lightmorph::Size loupeSize{115, 85};
constexpr double magnification = 1.2;
// Between the loupe and what it looks at.
constexpr double distance = 22.5;
constexpr double windowMargin = 6;
constexpr lightmorph::Size caretSize{2, 22};
constexpr double openingDuration = 0.5;
constexpr double openingBounce = 0.2;
constexpr double appearanceDuration = 0.15;
constexpr double closingDuration = 0.2;
constexpr double followDuration = 0.15;

// Within the safe area except its top, which it may cover, and under the line when it does not fit above.
lightmorph::Point centerBeside(const Window &window, const lightmorph::Rect &target) {
    const auto bounds = window.bounds();
    const auto safe = window.safeAreaInsets();
    const double left = safe.left + windowMargin + loupeSize.width / 2;
    const double right = bounds.size.width - safe.right - windowMargin - loupeSize.width / 2;
    const double top = windowMargin + loupeSize.height / 2;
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
TextLoupeSession::begin(lightmorph::Point point, const std::shared_ptr<View> &view) {
    const auto window = view ? view->window() : nullptr;
    if (!window) {
        return nullptr;
    }
    const std::shared_ptr<TextLoupeSession> session(new TextLoupeSession);
    session->view_ = view;
    const auto &loupe = session->loupe_ = std::make_shared<View>();
    loupe->layer()->setName("TextLoupe");
    loupe->setUserInteractionEnabled(false);
    loupe->setClipsToBounds(true);
    loupe->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    loupe->setBackgroundColor(Color::systemBackground());
    session->middle_ = std::make_shared<View>();
    loupe->addSubview(session->middle_);
    // It shows the layers themselves, with the caret, the selection and what hides a secure text.
    session->portal_ = std::make_shared<lightmorph::PortalLayer>();
    session->portal_->setSourceLayer(view->layer());
    session->portal_->setTransform(lightmorph::Transform3D::scale(magnification, magnification));
    session->middle_->layer()->addSublayer(session->portal_);
    const auto &glass = session->glass_ = std::make_shared<detail::glass::GlassGroupView>();
    glass->setUserInteractionEnabled(false);
    glass->setResolvedGlass(
        detail::glass::GlassMaterialProvider::resolve(
            {detail::glass::GlassVariant::Loupe,
             loupeSize,
             view->traitCollection().userInterfaceStyle,
             std::nullopt,
             view->traitCollection().displayScale}
        )
    );
    window->addSubview(loupe);
    window->addSubview(glass);
    glass->setFrame(window->bounds());
    glass->addTrackedElement(loupe);
    View::performWithoutAnimation([&] {
        session->resize(caretSize);
        loupe->setAlpha(0);
        glass->setAlpha(0);
        session->moveTo(point);
    });
    const auto place = loupe->center();
    View::performWithoutAnimation([&] { loupe->setCenter(session->focus_); });
    View::animateSpring(openingDuration, openingBounce, 0, 0, {}, [&] {
        session->resize(loupeSize);
        loupe->setCenter(place);
    });
    View::animate(appearanceDuration, [&] {
        loupe->setAlpha(1);
        glass->setAlpha(1);
    });
    return session;
}

TextLoupeSession::~TextLoupeSession() {
    invalidate();
}

void TextLoupeSession::resize(lightmorph::Size size) {
    loupe_->setBounds({0, 0, size.width, size.height});
    loupe_->layer()->setCornerRadius(std::min(size.width, size.height) / 2);
    middle_->setCenter({size.width / 2, size.height / 2});
}

void TextLoupeSession::moveTo(
    lightmorph::Point point, std::optional<lightmorph::Rect> caretRect, bool trackingCaret
) {
    const auto view = view_.lock();
    const auto window = view ? view->window() : nullptr;
    if (!loupe_ || !window) {
        return;
    }
    lightmorph::Rect target{point.x, point.y, 0, 0};
    if (caretRect) {
        target = {
            trackingCaret ? caretRect->origin.x : point.x,
            caretRect->origin.y,
            trackingCaret ? caretRect->size.width : 0,
            caretRect->size.height
        };
    }
    const lightmorph::Point focus{
        target.origin.x + target.size.width / 2, target.origin.y + target.size.height / 2
    };
    const auto bounds = view->bounds();
    // A portal has its source in its middle.
    portal_->setBounds({0, 0, bounds.size.width, bounds.size.height});
    portal_->setPosition(
        {magnification * (bounds.origin.x + bounds.size.width / 2 - focus.x),
         magnification * (bounds.origin.y + bounds.size.height / 2 - focus.y)}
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
    if (!loupe_) {
        return;
    }
    const auto loupe = loupe_;
    const auto glass = std::exchange(glass_, nullptr);
    View::animateSpring(
        closingDuration,
        0,
        0,
        0,
        {},
        [&] {
            resize(caretSize);
            loupe->setCenter(focus_);
            loupe->setAlpha(0);
            glass->setAlpha(0);
        },
        [loupe, glass, portal = std::exchange(portal_, nullptr)](bool) {
            glass->removeTrackedElement(loupe);
            glass->removeFromSuperview();
            loupe->removeFromSuperview();
            portal->setSourceLayer(nullptr);
        }
    );
    loupe_ = nullptr;
}
} // namespace morphglass
