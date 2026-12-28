//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Text/TextEditing/TextSelection.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Source/Text/TextEditing/TextSpans.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Events/Event.h"
#include "Morphglass/Events/Touch.h"
#include "Morphglass/Gestures/LongPressGestureRecognizer/LongPressGestureRecognizer.h"
#include "Morphglass/Interactions/TextLoupeSession/TextLoupeSession.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace morphglass::detail {
namespace {
constexpr double knobRadius = 25.0 / 3;
// How far the knob's middle is beyond the end of the stem.
constexpr double knobOffset = 16.0 / 3;

// The thin stems overlap the edges of the highlight. Only the knobs extend the hit area,
// so touching the text between two close endpoints can still collapse a short selection.
class Handle final : public View {
    public:
    explicit Handle(bool leading) : leading_(leading) {
        layer()->setName(leading ? "TextSelectionStart" : "TextSelectionEnd");
        layer()->setCornerRadius(1);
        dot_ = std::make_shared<lightmorph::Layer>();
        dot_->setCornerRadius(knobRadius);
        dot_->setShadowOpacity(0.3f);
        dot_->setShadowRadius(8);
        dot_->setShadowOffset({0, 2});
        layer()->addSublayer(dot_);
    }

    bool pointInside(lightmorph::Point point) const override {
        return std::abs(point.x - 1) <= 12 && std::abs(point.y - knob()) < 11;
    }

    void layoutSubviews() override {
        dot_->setFrame({1 - knobRadius, knob() - knobRadius, 2 * knobRadius, 2 * knobRadius});
        const auto color = textColorsOf(*this).handles;
        dot_->setBackgroundColor(color.components(traitCollection()));
        setBackgroundColor(color);
    }

    void tintColorDidChange() override {
        View::tintColorDidChange();
        setNeedsLayout();
    }

    // It is placed by the selection, and its knob is seen beyond the text.
    void updatePrivateSubviewGeometry(lightmorph::Rect) override {}

    void updatePrivateSubviewClipping(const std::shared_ptr<lightmorph::Layer> &) override {}

    void traitCollectionDidChange(const TraitCollection &previous) override {
        View::traitCollectionDidChange(previous);
        setNeedsLayout();
    }

    private:
    double knob() const {
        return leading_ ? -knobOffset : bounds().size.height + knobOffset;
    }

    bool leading_;
    std::shared_ptr<lightmorph::Layer> dot_;
};
} // namespace

TextSelection::TextSelection(
    TextEditor &editor,
    std::function<lightmorph::Rect(size_t)> caret,
    std::function<lightmorph::Rect(bool)> edge,
    std::function<size_t(lightmorph::Point)> offset,
    std::function<void()> changed
)
    : editor_(editor), caret_(std::move(caret)), edge_(std::move(edge)), offset_(std::move(offset)),
      changed_(std::move(changed)) {}

TextSelection::~TextSelection() {
    hideLoupe();
}

void TextSelection::install(const std::shared_ptr<View> &owner) {
    owner_ = owner;
    press_ = std::make_shared<LongPressGestureRecognizer>(0.43);
    press_->setDelegate(shared_from_this());
    press_->addTarget(shared_from_this(), &TextSelection::held);
    owner->addGestureRecognizer(press_);
    menu_ = std::make_shared<EditMenuInteraction>(weak_from_this());
    owner->addInteraction(menu_);
    direct_ = owner->traitCollection().userInterfaceIdiom != UserInterfaceIdiom::Mac;
}

bool TextSelection::shouldReceiveTouch(const GestureRecognizer &, const Touch &touch) {
    return touch.type() == PointerKind::Touch && touch.view() == owner_.lock() && touch.tapCount() < 2;
}

bool TextSelection::begin(const std::shared_ptr<Touch> &touch, const Event &event) {
    const auto view = owner_.lock();
    const auto location = view ? touch->locationInView(view) : std::nullopt;
    if (!location) {
        return false;
    }
    const bool extends = (event.modifierFlags() & KeyModifierFlags::Shift) != KeyModifierFlags::None;
    tap_.reset();
    if (touch->type() == PointerKind::Touch && touch->tapCount() < 2 && !extends) {
        // A finger may be there to scroll or to hold: it acts once it lifts.
        if (!view->isFirstResponder() && !view->canBecomeFirstResponder()) {
            return false;
        }
        tap_ = location;
        return true;
    }
    if (!view->isFirstResponder() && !view->becomeFirstResponder()) {
        return false;
    }
    const size_t offset = offset_(*location);
    const bool secret = dynamic_cast<TextInput &>(*view).isSecureTextEntry();
    menu_->dismissMenu();
    direct_ = touch->type() == PointerKind::Touch;
    dragsWords_ = touch->tapCount() == 2 && !secret;
    if (extends && touch->tapCount() < 2) {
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
        if (tap_) {
            if (std::hypot(location->x - tap_->x, location->y - tap_->y) > 10) {
                tap_.reset();
            }
            return;
        }
        if (direct_ && !dragsWords_) {
            return;
        }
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
    if (const auto point = std::exchange(tap_, std::nullopt)) {
        tap(*point);
    } else if (direct_ && editor_.selection().length) {
        showMenu();
    }
}

// The caret goes to the nearest end of the word, and the menu opens where the caret already was.
void TextSelection::tap(lightmorph::Point point) {
    const auto owner = owner_.lock();
    if (!owner || loupe_) {
        return;
    }
    const bool focused = owner->isFirstResponder();
    if (!focused && !owner->becomeFirstResponder()) {
        return;
    }
    menu_->dismissMenu();
    direct_ = true;
    size_t offset = offset_(point);
    const auto word = dynamic_cast<TextInput &>(*owner).isSecureTextEntry()
                          ? TextRange{0, editor_.text().size()}
                          : editor_.wordAt(offset);
    const double line = caret_(offset).origin.y;
    double nearest = std::numeric_limits<double>::infinity();
    for (const size_t end : {word.end(), word.location}) {
        const auto edge = caret_(end).origin;
        if (edge.y == line && std::abs(edge.x - point.x) < nearest) {
            nearest = std::abs(edge.x - point.x);
            offset = end;
        }
    }
    const bool repeated = focused && editor_.selection() == TextRange{offset, 0};
    editor_.select(offset, offset);
    changed_();
    if (repeated) {
        showMenu();
    }
}

void TextSelection::dismiss() {
    direct_ = false;
    menu_->dismissMenu();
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
    const bool editable = dynamic_cast<TextInput &>(*owner).isEditable();
    if (gesture.state() == GestureState::Began || gesture.state() == GestureState::Changed) {
        const auto location = gesture.locationInView(owner);
        if (location && (owner->isFirstResponder() || owner->becomeFirstResponder())) {
            direct_ = true;
            menu_->dismissMenu();
            tap_.reset();
            const size_t caret = offset_(*location);
            if (editable) {
                editor_.select(caret, caret);
            } else {
                // Text that is only read has no caret to place: its words are selected.
                const auto word = editor_.wordAt(caret);
                if (gesture.state() == GestureState::Began) {
                    dragOrigin_ = word;
                }
                editor_.select(
                    std::min(dragOrigin_.location, word.location), std::max(dragOrigin_.end(), word.end())
                );
            }
            changed_();
            showLoupe(caret_(caret));
        }
    } else {
        hideLoupe();
        if (gesture.state() == GestureState::Ended && !editable) {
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
            menu_->dismissMenu();
            const auto rect = edge_(start);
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

bool TextSelection::containsHandle(lightmorph::Point point) const {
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
    if (!direct_) {
        dismiss();
        return;
    }
    if (!owner || !owner->isFirstResponder() || editor_.markedRange()) {
        dismiss();
        // Until a pointer or a key is used, a touch screen has handles.
        direct_ = owner && owner->traitCollection().userInterfaceIdiom != UserInterfaceIdiom::Mac;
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
            owner->addPrivateSubview(handle);
        }
        if (handle) {
            const auto frame = edge_(i == 0);
            const auto point = frame.origin;
            handle->setHidden(
                !range.length || point.x < bounds.origin.x || point.x > bounds.origin.x + bounds.size.width ||
                point.y + frame.size.height < bounds.origin.y ||
                point.y > bounds.origin.y + bounds.size.height
            );
            handle->setFrame(
                {point.x - bounds.origin.x, point.y - bounds.origin.y, frame.size.width, frame.size.height}
            );
        }
    }
    menu_->updateVisibleMenuPosition();
    if (loupe_) {
        showLoupe(caret_(editor_.head()));
    }
}

void TextSelection::showLoupe(lightmorph::Rect caret) {
    const lightmorph::Point point{caret.origin.x, caret.origin.y + caret.size.height / 2};
    if (!loupe_) {
        loupe_ = TextLoupeSession::begin(point, owner_.lock());
    }
    if (loupe_) {
        loupe_->moveTo(point, caret, true);
    }
}

void TextSelection::hideLoupe() {
    loupe_.reset();
}

void TextSelection::showMenu() {
    const auto owner = owner_.lock();
    if (owner && owner->window() && owner->isFirstResponder() && !editor_.markedRange()) {
        menu_->presentEditMenu({});
    }
}

std::shared_ptr<Menu>
TextSelection::menuForConfiguration(EditMenuInteraction &, const EditMenuConfiguration &) {
    const auto owner = owner_.lock();
    std::vector<std::shared_ptr<MenuElement>> elements;
    const auto add = [&](std::string title, const std::string &action) {
        if (owner->canPerformAction(action, owner)) {
            elements.push_back(Action::create(std::move(title), [weak = weak_from_this(), action](auto &) {
                if (const auto selection = weak.lock()) {
                    selection->perform(action);
                }
            }));
        }
    };
    add(Localization::text("Cut"), "cut");
    add(Localization::text("Copy"), "copy");
    add(Localization::text("Paste"), "paste");
    if (!editor_.selection().length && !editor_.text().empty()) {
        elements.push_back(Action::create(Localization::text("Select"), [weak = weak_from_this()](auto &) {
            if (const auto selection = weak.lock()) {
                const auto word = selection->editor_.wordAt(selection->editor_.head());
                selection->editor_.select(word.location, word.end());
                selection->changed_();
                selection->showMenu();
            }
        }));
    }
    add(Localization::text("Select All"), "selectAll");
    return Menu::create(std::move(elements));
}

std::optional<lightmorph::Rect>
TextSelection::targetRectForConfiguration(EditMenuInteraction &, const EditMenuConfiguration &) {
    const auto start = edge_(true);
    const auto end = edge_(false);
    const double bottom = end.origin.y + end.size.height;
    if (bottom > start.origin.y + start.size.height + 1) {
        // It fills the lines that it goes on to.
        const auto bounds = owner_.lock()->bounds();
        return lightmorph::Rect{bounds.origin.x, start.origin.y, bounds.size.width, bottom - start.origin.y};
    }
    const auto [left, right] = std::minmax(start.origin.x, end.origin.x);
    return lightmorph::Rect{left, start.origin.y, right + end.size.width - left, start.size.height};
}

void TextSelection::perform(std::string action) {
    const auto owner = owner_.lock();
    if (owner && owner->isFirstResponder() && owner->canPerformAction(action, owner)) {
        owner->performAction(action, owner, nullptr);
        if (action == "selectAll") {
            showMenu();
        }
    }
}
} // namespace morphglass::detail
