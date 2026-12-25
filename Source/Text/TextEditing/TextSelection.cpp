//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Text/TextEditing/TextSelection.h"
#include "Scene/PortalLayer.h"
#include "UiUi/Application/Window.h"
#include "UiUi/Events/Event.h"
#include "UiUi/Events/Touch.h"
#include "UiUi/Gestures/LongPressGestureRecognizer/LongPressGestureRecognizer.h"
#include "UiUi/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "UiUi/Views/Button/Button.h"
#include "UiUi/Views/VisualEffectView/VisualEffectView.h"
#include <algorithm>
#include <cmath>

namespace uiui::detail {
namespace {
// The thin stems overlap the edges of the highlight. Only the knobs extend the hit area,
// so touching the text between two close endpoints can still collapse a short selection.
class Handle final : public View {
    public:
    explicit Handle(bool leading) : leading_(leading) {
        layer()->setName(leading ? "TextSelectionStart" : "TextSelectionEnd");
        dot_ = std::make_shared<ipr::Layer>();
        dot_->setCornerRadius(5);
        layer()->addSublayer(dot_);
    }

    bool pointInside(ipr::Point point) const override {
        return std::abs(point.x - 1) <= 12 &&
               std::abs(point.y - (leading_ ? -4 : bounds().size.height + 4)) < 11;
    }

    void layoutSubviews() override {
        dot_->setFrame({-4, leading_ ? -9.0 : bounds().size.height - 1, 10, 10});
        dot_->setBackgroundColor(tintColor().components(traitCollection()));
        setBackgroundColor(tintColor());
    }

    void tintColorDidChange() override {
        View::tintColorDidChange();
        setNeedsLayout();
    }

    private:
    bool leading_;
    std::shared_ptr<ipr::Layer> dot_;
};

// Keep a floating item within the safe area, moving it under the line when it can't fit above.
ipr::Rect frameBeside(const View &owner, ipr::Rect caret, ipr::Size size) {
    const auto window = owner.window();
    const auto bounds = window->bounds();
    const auto safe = window->safeAreaInsets();
    const double left = bounds.origin.x + safe.left + 6;
    const double right = bounds.origin.x + bounds.size.width - safe.right - 6;
    const double top = bounds.origin.y + safe.top + 6;
    const double bottom = bounds.origin.y + bounds.size.height - safe.bottom - 6;
    const auto point = owner.convertPointToView(caret.origin, window).value_or(caret.origin);
    const double x = point.x + (caret.size.width - size.width) / 2;
    const double above = point.y - size.height - 14;
    const double y = above < top ? point.y + caret.size.height + 14 : above;
    return {
        std::clamp(x, left, std::max(left, right - size.width)),
        std::clamp(y, top, std::max(top, bottom - size.height)),
        size.width,
        size.height
    };
}
} // namespace

TextSelection::TextSelection(
    TextEditor &editor,
    std::function<ipr::Rect(size_t)> caret,
    std::function<size_t(ipr::Point)> offset,
    std::function<void()> changed
)
    : editor_(editor), caret_(std::move(caret)), offset_(std::move(offset)), changed_(std::move(changed)) {}

TextSelection::~TextSelection() {
    hideMenu();
    hideLoupe();
}

void TextSelection::install(const std::shared_ptr<View> &owner) {
    owner_ = owner;
    press_ = std::make_shared<LongPressGestureRecognizer>(0.43);
    press_->setDelegate(shared_from_this());
    press_->addTarget(shared_from_this(), &TextSelection::held);
    owner->addGestureRecognizer(press_);
}

bool TextSelection::shouldReceiveTouch(const GestureRecognizer &gesture, const Touch &touch) {
    if (&gesture == press_.get()) {
        return touch.type() == PointerKind::Touch && touch.view() == owner_.lock() && touch.tapCount() < 2;
    }
    const auto hit = touch.view();
    return menu_ && hit && hit != menu_ && !hit->isDescendantOfView(menu_);
}

bool TextSelection::begin(const std::shared_ptr<Touch> &touch, const Event &event) {
    const auto view = owner_.lock();
    const auto location = view ? touch->locationInView(view) : std::nullopt;
    if (!location) {
        return false;
    }
    const bool focused = view->isFirstResponder();
    if (!focused && !view->becomeFirstResponder()) {
        return false;
    }
    const size_t offset = offset_(*location);
    const bool secret = dynamic_cast<TextInput &>(*view).isSecureTextEntry();
    repeatTap_ = focused && !menu_ && editor_.selection() == TextRange{offset, 0};
    hideMenu();
    direct_ = touch->type() == PointerKind::Touch;
    dragsWords_ = touch->tapCount() == 2 && !secret;
    if ((event.modifierFlags() & KeyModifierFlags::Shift) != KeyModifierFlags::None &&
        touch->tapCount() < 2) {
        dragOrigin_ = {editor_.anchor(), 0};
        editor_.select(editor_.anchor(), offset);
    } else {
        dragOrigin_ = touch->tapCount() >= 3 || (touch->tapCount() == 2 && secret)
                          ? TextRange{0, editor_.text().size()}
                      : dragsWords_ ? editor_.wordAt(offset)
                                    : TextRange{offset, 0};
        editor_.select(dragOrigin_.location, dragOrigin_.end());
    }
    changed_();
    return true;
}

void TextSelection::move(const std::shared_ptr<Touch> &touch) {
    const auto owner = owner_.lock();
    if (!owner || loupe_) {
        return;
    }
    if (const auto location = touch->locationInView(owner)) {
        const size_t offset = offset_(*location);
        const auto reached = dragsWords_ ? editor_.wordAt(offset) : TextRange{offset, 0};
        if (reached.location < dragOrigin_.location) {
            editor_.select(dragOrigin_.end(), reached.location);
        } else {
            editor_.select(dragOrigin_.location, std::max(dragOrigin_.end(), reached.end()));
        }
        changed_();
    }
}

void TextSelection::end() {
    if (direct_ && (repeatTap_ || editor_.selection().length)) {
        showMenu();
    }
}

void TextSelection::dismiss() {
    direct_ = false;
    hideMenu();
    hideLoupe();
    for (const auto &handle : handles_) {
        if (handle) {
            handle->setHidden(true);
        }
    }
}

void TextSelection::held(LongPressGestureRecognizer &gesture) {
    const auto owner = owner_.lock();
    if (!owner || !owner->window()) {
        return;
    }
    if (gesture.state() == GestureState::Began || gesture.state() == GestureState::Changed) {
        const auto location = gesture.locationInView(owner);
        if (location && (owner->isFirstResponder() || owner->becomeFirstResponder())) {
            direct_ = true;
            hideMenu();
            const size_t caret = offset_(*location);
            editor_.select(caret, caret);
            changed_();
            showLoupe(caret_(caret));
        }
    } else {
        hideLoupe();
        if (gesture.state() == GestureState::Ended) {
            showMenu();
        }
    }
}

void TextSelection::dragged(LongPressGestureRecognizer &gesture) {
    const auto owner = owner_.lock();
    if (!owner || !owner->isFirstResponder()) {
        return;
    }
    if (gesture.state() == GestureState::Began || gesture.state() == GestureState::Changed) {
        const auto point = gesture.locationInView(owner);
        if (!point) {
            return;
        }
        const bool start = gesture.view() == handles_[0];
        if (gesture.state() == GestureState::Began) {
            hideMenu();
            const auto range = editor_.selection();
            const auto rect = caret_(start ? range.location : range.end());
            handleOffset_ = {rect.origin.x - point->x, rect.origin.y + rect.size.height / 2 - point->y};
        }
        const auto offset = offset_({point->x + handleOffset_.x, point->y + handleOffset_.y});
        const auto range = editor_.selection();
        const auto anchor = start ? range.end() : range.location;
        const auto limit = editor_.offset(anchor, start ? -1 : 1, TextEditor::Unit::Character);
        editor_.select(anchor, start ? std::min(limit, offset) : std::max(limit, offset));
        changed_();
        showLoupe(caret_(editor_.head()));
    } else {
        hideLoupe();
        if (gesture.state() == GestureState::Ended) {
            showMenu();
        }
    }
}

bool TextSelection::containsHandle(ipr::Point point) const {
    for (const auto &handle : handles_) {
        if (handle && !handle->isHidden()) {
            const auto local = handle->convertPointFromSuperview(point);
            if (local && handle->pointInside(*local)) {
                return true;
            }
        }
    }
    return false;
}

void TextSelection::layout() {
    const auto owner = owner_.lock();
    if (!owner || !owner->isFirstResponder() || editor_.markedRange() || !direct_) {
        dismiss();
        return;
    }
    const auto range = editor_.selection();
    const auto bounds = owner->bounds();
    for (size_t i = 0; i < handles_.size(); ++i) {
        auto &handle = handles_[i];
        if (range.length && !handle) {
            handle = std::make_shared<Handle>(i == 0);
            auto drag = std::make_shared<LongPressGestureRecognizer>(0);
            drag->addTarget(shared_from_this(), &TextSelection::dragged);
            handle->addGestureRecognizer(drag);
            owner->addSubview(handle);
        }
        if (handle) {
            const auto frame = caret_(i == 0 ? range.location : range.end());
            const auto point = frame.origin;
            handle->setHidden(
                !range.length || point.x < bounds.origin.x || point.x > bounds.origin.x + bounds.size.width ||
                point.y + frame.size.height < bounds.origin.y ||
                point.y > bounds.origin.y + bounds.size.height
            );
            handle->setFrame(frame);
        }
    }
    if (menu_ && owner->window()) {
        const auto start = caret_(range.location);
        const auto end = caret_(range.end());
        ipr::Rect anchor = start;
        if (start.origin.y == end.origin.y) {
            anchor.origin.x = (start.origin.x + end.origin.x) / 2;
        }
        menu_->setFrame(frameBeside(*owner, anchor, menu_->bounds().size));
    }
    if (loupe_) {
        showLoupe(caret_(editor_.head()));
    }
}

void TextSelection::showLoupe(ipr::Rect caret) {
    const auto owner = owner_.lock();
    if (!owner || !owner->window()) {
        return;
    }
    if (!loupe_) {
        loupe_ = std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(GlassEffectStyle::Regular));
        loupe_->layer()->setName("TextLoupe");
        loupe_->setContinuousCornerRadius(25);
        loupe_->setUserInteractionEnabled(false);
        auto viewport = std::make_shared<View>();
        viewport->setFrame({3, 3, 94, 44});
        viewport->setClipsToBounds(true);
        viewport->layer()->setCornerRadius(22);
        viewport->setBackgroundColor(Color::systemBackground());
        loupe_->contentView()->addSubview(viewport);
        portal_ = std::make_shared<ipr::PortalLayer>();
        portal_->setSourceLayer(owner->layer());
        portal_->setAnchorPoint({0, 0});
        portal_->setTransform(ipr::Transform3D::scale(1.45, 1.45));
        viewport->layer()->addSublayer(portal_);
        owner->window()->addSubview(loupe_);
    }
    // Replay the actual field layers, including the caret, selection and any secure bullets.
    const auto bounds = owner->bounds();
    portal_->setBounds({0, 0, bounds.size.width, bounds.size.height});
    portal_->setPosition(
        {47 - 1.45 * (caret.origin.x - bounds.origin.x),
         22 - 1.45 * (caret.origin.y + caret.size.height / 2 - bounds.origin.y)}
    );
    loupe_->setFrame(frameBeside(*owner, caret, {100, 50}));
}

void TextSelection::hideLoupe() {
    if (loupe_) {
        loupe_->removeFromSuperview();
        portal_->setSourceLayer(nullptr);
        portal_.reset();
        loupe_.reset();
    }
}

void TextSelection::showMenu() {
    const auto owner = owner_.lock();
    if (!owner || !owner->window() || !owner->isFirstResponder() || editor_.markedRange()) {
        return;
    }
    hideMenu();
    const auto window = owner->window();
    const auto safe = window->safeAreaInsets();
    const double available = std::max(1.0, window->bounds().size.width - safe.left - safe.right - 12);
    auto menu = std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(GlassEffectStyle::Regular));
    menu->layer()->setName("TextEditMenu");
    menu->setContinuousCornerRadius(22);
    double x = 6;
    double y = 3;
    double width = 0;
    const auto add = [&](std::string title, std::string action) {
        if (!owner->canPerformAction(action, owner)) {
            return;
        }
        auto button = std::make_shared<Button>(ButtonType::System);
        button->setTitle(std::move(title));
        button->setTitleColor(Color::label());
        button->setTitleFontSize(15);
        button->setAction([weak = weak_from_this(), action](const auto &) {
            if (const auto selection = weak.lock()) {
                selection->perform(action);
            }
        });
        const double w = std::min(
            std::max(1.0, available - 12), std::max(44.0, std::ceil(button->sizeThatFits({}).width) + 16)
        );
        if (x > 6 && x + w + 6 > available) {
            x = 6;
            y += 38;
        }
        button->setFrame({x, y, w, 38});
        menu->contentView()->addSubview(button);
        x += w;
        width = std::max(width, x + 6);
    };
    add("Cut", "cut");
    add("Copy", "copy");
    add("Paste", "paste");
    add("Select All", "selectAll");
    if (width == 0) {
        return;
    }
    menu_ = menu;
    menu_->setFrame({0, 0, width, y + 41});
    window->addSubview(menu_);
    outside_ = std::make_shared<TapGestureRecognizer>();
    outside_->setCancelsTouchesInView(false);
    outside_->setSimultaneousRecognition([](const auto &) { return true; });
    outside_->setDelegate(shared_from_this());
    outside_->addTarget(shared_from_this(), &TextSelection::hideMenu);
    window->addGestureRecognizer(outside_);
    layout();
}

void TextSelection::hideMenu() {
    if (menu_) {
        if (const auto host = outside_->view()) {
            host->removeGestureRecognizer(outside_);
        }
        outside_.reset();
        menu_->removeFromSuperview();
        menu_.reset();
    }
}

void TextSelection::perform(std::string action) {
    hideMenu();
    const auto owner = owner_.lock();
    if (owner && owner->isFirstResponder() && owner->canPerformAction(action, owner)) {
        owner->performAction(action, owner, nullptr);
        if (action == "selectAll") {
            showMenu();
        }
    }
}
} // namespace uiui::detail
