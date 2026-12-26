//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Interactions/EditMenuInteraction/EditMenuInteraction.h"
#include "Source/Animation/ViewAnimation/InProcessAnimationHost.h"
#include "Source/Interactions/PassthroughScrollInteraction/PassthroughScrollGestureRecognizer.h"
#include "Source/Menus/ContextMenu/Internal/ContextMenuView.h"
#include "Source/Menus/ContextMenu/Internal/SelectionView.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Gestures/LongPressGestureRecognizer/LongPressGestureRecognizer.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include <algorithm>
#include <cmath>

namespace morphglass {
namespace {
constexpr double barHeight = 44;
constexpr double itemHeight = 36;
constexpr double itemPadding = 16;
constexpr double barPadding = 4;
constexpr double separatorHeight = 18;
// The button at the end goes a little over the last command.
constexpr double moreOverlap = 2;
constexpr double margin = 16;
constexpr double gap = 15;
constexpr double closedScale = 0.2;
constexpr detail::SpringAnimationBehavior opening{.dampingRatio = 0.85, .response = 0.275};
constexpr detail::SpringAnimationBehavior closing{.dampingRatio = 0.85, .response = 0.325};

// What is seen of the menu: the children of menus displayed inline are its own.
void collect(const Menu &menu, std::vector<std::shared_ptr<MenuElement>> &elements) {
    for (const auto &element : menu.children()) {
        if (!element->isVisible()) {
            continue;
        }
        const auto inner = std::dynamic_pointer_cast<Menu>(element);
        if (inner && contains(inner->options(), MenuOptions::DisplayInline)) {
            collect(*inner, elements);
        } else {
            elements.push_back(element);
        }
    }
}

std::shared_ptr<Button> makeItem(ButtonConfiguration configuration, bool enabled) {
    configuration.foregroundColor = enabled ? Color::label() : Color::tertiaryLabel();
    configuration.cornerRadius = ButtonConfiguration::capsule;
    auto button = std::make_shared<Button>();
    button->setEnabled(enabled);
    button->setAutomaticallyUpdatesConfiguration(false);
    button->setConfiguration(std::move(configuration));
    return button;
}
} // namespace

EditMenuInteraction::~EditMenuInteraction() {
    removeBar(false);
}

void EditMenuInteraction::presentEditMenu(EditMenuConfiguration configuration) {
    const auto lifetime = shared_from_this();
    if (bar_) {
        dismissMenu();
    }
    configuration_ = std::move(configuration);
    if (!showBar()) {
        return;
    }
    if (const auto delegate = delegate_.lock()) {
        delegate->willPresentMenu(*this, configuration_);
    }
    if (bar_) {
        const auto bar = bar_;
        View::performWithoutAnimation([&] {
            bar->setAlpha(0);
            bar->setTransform(closedTransform(*bar));
        });
        detail::animateUsingSpringBehavior(opening, false, [&] {
            bar->setAlpha(1);
            bar->setTransform({});
        });
    }
}

void EditMenuInteraction::dismissMenu() {
    if (!bar_) {
        return;
    }
    const auto lifetime = shared_from_this();
    removeBar(true);
    if (const auto delegate = delegate_.lock()) {
        delegate->willDismissMenu(*this, configuration_);
    }
}

void EditMenuInteraction::reloadVisibleMenu() {
    if (bar_) {
        removeBar(false);
        showBar();
    }
}

void EditMenuInteraction::updateVisibleMenuPosition(bool animated) {
    if (!bar_ || !view()->window()) {
        return;
    }
    const auto place = [this] {
        const auto rect = frame();
        // It may be scaled.
        bar_->setCenter({rect.origin.x + rect.size.width / 2, rect.origin.y + rect.size.height / 2});
    };
    if (animated) {
        detail::animateUsingSpringBehavior(opening, false, place);
    } else {
        place();
    }
}

bool EditMenuInteraction::shouldReceiveTouch(const GestureRecognizer &, const Touch &touch) {
    const auto hit = touch.view();
    return bar_ && expanded_.expired() && hit && hit != bar_ && !hit->isDescendantOfView(bar_);
}

void EditMenuInteraction::didMoveToWindow(const std::shared_ptr<Window> &, const std::shared_ptr<Window> &) {
    removeBar(false);
}

bool EditMenuInteraction::showBar() {
    const auto owner = view();
    const auto window = owner ? owner->window() : nullptr;
    const auto delegate = delegate_.lock();
    const auto menu = window && delegate ? delegate->menuForConfiguration(*this, configuration_) : nullptr;
    std::vector<std::shared_ptr<MenuElement>> elements;
    if (menu) {
        collect(*menu, elements);
    }
    if (elements.empty()) {
        return false;
    }
    const auto safe = window->safeAreaInsets();
    const double available = window->bounds().size.width - safe.left - safe.right - 2 * margin;
    const auto weak = std::weak_ptr(std::static_pointer_cast<EditMenuInteraction>(shared_from_this()));
    std::vector<std::shared_ptr<Button>> buttons;
    double width = 2 * barPadding;
    for (const auto &element : elements) {
        ButtonConfiguration configuration;
        configuration.fontSize = 15;
        configuration.contentInsets = {0, itemPadding, 0, itemPadding};
        if (element->title().empty()) {
            configuration.image = element->image();
        } else {
            configuration.title = element->title();
        }
        const auto button = makeItem(std::move(configuration), element->canBeHighlighted());
        if (const auto inner = std::dynamic_pointer_cast<Menu>(element)) {
            button->setMenu(inner);
            button->setShowsMenuAsPrimaryAction(true);
        } else {
            button->setAction([weak, element](const auto &) {
                if (const auto self = weak.lock()) {
                    self->perform(element);
                }
            });
        }
        button->setBounds({0, 0, button->sizeThatFits({}).width, itemHeight});
        width += button->bounds().size.width;
        buttons.push_back(button);
    }
    trailing_ = 2 * barPadding;
    std::shared_ptr<Button> more;
    if (width > available) {
        ButtonConfiguration configuration;
        configuration.image =
            Image::systemNamed("chevron.forward", ImageSymbolConfiguration::withPointSize(15));
        configuration.contentInsets = {};
        configuration.backgroundColor = Color::quaternarySystemFill();
        more = makeItem(std::move(configuration), true);
        more->layer()->setName("EditMenuMore");
        more->setBounds({0, 0, itemHeight, itemHeight});
        more->setAction([weak, menu](const auto &sender) {
            if (const auto self = weak.lock()) {
                self->expand(menu, std::static_pointer_cast<View>(sender));
            }
        });
        width += itemHeight - moreOverlap;
        trailing_ = barPadding + moreOverlap;
        // The last ones before it leave until it fits.
        while (width > available && buttons.size() > 1) {
            width -= buttons.back()->bounds().size.width;
            buttons.pop_back();
        }
    }
    const auto effect = GlassEffect::effectWithStyle(GlassEffectStyle::Regular);
    effect->setInteractive(true);
    bar_ = std::make_shared<VisualEffectView>(effect);
    bar_->layer()->setName("EditMenu");
    bar_->setContinuousCornerRadius(barHeight / 2);
    bar_->setBounds({0, 0, width, barHeight});
    const bool reversed =
        owner->effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const auto place = [&](const std::shared_ptr<View> &view, double x, lightmorph::Size size) {
        view->setFrame(
            {reversed ? width - x - size.width : x, (barHeight - size.height) / 2, size.width, size.height}
        );
        bar_->contentView()->addSubview(view);
    };
    const auto selection = std::make_shared<detail::contextMenu::SelectionView>();
    bar_->contentView()->addSubview(selection);
    double x = barPadding;
    std::vector<std::shared_ptr<View>> separators;
    for (const auto &button : buttons) {
        if (button != buttons.front()) {
            separators.push_back(std::make_shared<View>());
            separators.back()->setUserInteractionEnabled(false);
            separators.back()->setBackgroundColor(Color::separator());
            place(separators.back(), x, {1, separatorHeight});
        }
        place(button, x, button->bounds().size);
        x += button->bounds().size.width;
    }
    if (more) {
        place(more, x - moreOverlap, more->bounds().size);
        buttons.push_back(more);
    }
    for (size_t index = 0; index < buttons.size(); ++index) {
        const auto separator = [&](size_t index) {
            return index < separators.size() ? separators[index] : nullptr;
        };
        // The highlight fills a held command, and the lines beside it leave.
        const auto update = [selection = std::weak_ptr(selection),
                             before = std::weak_ptr(index > 0 ? separator(index - 1) : nullptr),
                             after = std::weak_ptr(separator(index)),
                             held = false](const std::shared_ptr<Button> &button) mutable {
            const auto highlight = selection.lock();
            if (!highlight || held == button->isHighlighted()) {
                return;
            }
            held = button->isHighlighted();
            if (held) {
                const auto center = button->center();
                const auto size = button->bounds().size;
                highlight->moveTo(
                    {center.x - size.width / 2, center.y - size.height / 2, size.width, size.height},
                    size.height / 2
                );
            } else {
                highlight->hide();
            }
            for (const auto &beside : {before.lock(), after.lock()}) {
                if (beside) {
                    beside->setAlpha(held ? 0 : 1);
                }
            }
        };
        buttons[index]->setConfigurationUpdateHandler(update);
    }
    updateVisibleMenuPosition();
    window->addSubview(bar_);
    // It leaves as soon as something else is touched, which still gets the touch or the scroll.
    const auto press = std::make_shared<LongPressGestureRecognizer>(0);
    const auto scroll = std::make_shared<detail::PassthroughScrollGestureRecognizer>();
    scroll->setShouldReceive([](const PointerEvent &) { return false; });
    scroll->setShouldReceiveScroll([this](lightmorph::Point location) {
        const auto point = bar_ ? bar_->convertPointFromSuperview(location) : std::nullopt;
        return point && expanded_.expired() && !bar_->pointInside(*point);
    });
    outside_ = {press, scroll};
    const auto self = std::static_pointer_cast<EditMenuInteraction>(shared_from_this());
    for (const auto &recognizer : outside_) {
        recognizer->setCancelsTouchesInView(false);
        recognizer->setSimultaneousRecognition([](const auto &) { return true; });
        recognizer->setDelegate(self);
        window->addGestureRecognizer(recognizer);
    }
    press->addTarget(self, &EditMenuInteraction::dismissMenu);
    scroll->addTarget(self, &EditMenuInteraction::dismissMenu);
    window->setKeyCommand(this, KeyCommand{.key = Key::Escape, .modifiers = 0, .handler = [weak] {
                                               if (const auto self = weak.lock()) {
                                                   self->dismissMenu();
                                               }
                                           }});
    return true;
}

void EditMenuInteraction::removeBar(bool animated) {
    if (!bar_) {
        return;
    }
    const auto outside = std::exchange(outside_, {});
    if (const auto host = outside.front()->view()) {
        for (const auto &recognizer : outside) {
            host->removeGestureRecognizer(recognizer);
        }
        std::static_pointer_cast<Window>(host)->setKeyCommand(this, {});
    }
    const auto bar = std::exchange(bar_, nullptr);
    if (!animated) {
        bar->removeFromSuperview();
        return;
    }
    bar->setUserInteractionEnabled(false);
    detail::animateUsingSpringBehavior(
        closing,
        false,
        [&] {
            bar->setAlpha(0);
            bar->setTransform(closedTransform(*bar));
        },
        [bar](bool) { bar->removeFromSuperview(); }
    );
}

void EditMenuInteraction::expand(const std::shared_ptr<Menu> &menu, const std::shared_ptr<View> &item) {
    auto source = detail::contextMenu::sourceInGlass(bar_, item);
    if (!source) {
        return;
    }
    source->prioritizesFirstElements = true;
    const auto view = std::make_shared<detail::contextMenu::ContextMenuView>(menu, *std::move(source));
    expanded_ = view;
    view->setDidDismiss([weak = weak_from_this()] {
        if (const auto self = weak.lock()) {
            std::static_pointer_cast<EditMenuInteraction>(self)->dismissMenu();
        }
    });
    const auto window = bar_->window();
    window->addSubview(view);
    view->setFrame(window->bounds());
    view->present(true);
}

void EditMenuInteraction::perform(const std::shared_ptr<MenuElement> &element) {
    const auto lifetime = shared_from_this();
    const auto action = std::static_pointer_cast<Action>(element);
    if (!action->keepsMenuPresented()) {
        dismissMenu();
    }
    action->performWithSender(view());
}

lightmorph::Rect EditMenuInteraction::anchor() const {
    const auto owner = view();
    const auto delegate = delegate_.lock();
    const auto target =
        delegate
            ? delegate->targetRectForConfiguration(const_cast<EditMenuInteraction &>(*this), configuration_)
            : std::nullopt;
    auto anchor =
        target.value_or(lightmorph::Rect{configuration_.sourcePoint.x, configuration_.sourcePoint.y, 0, 0});
    anchor.origin = owner->convertPointToView(anchor.origin, owner->window()).value_or(anchor.origin);
    return anchor;
}

// It opens from what it points at.
lightmorph::Transform3D EditMenuInteraction::closedTransform(const View &bar) const {
    const double side = anchor_.origin.y < bar.center().y ? -barHeight / 2 : barHeight / 2;
    const double across = anchor_.origin.x + anchor_.size.width / 2 - bar.center().x;
    auto transform = lightmorph::Transform3D::scale(closedScale, closedScale);
    transform.m41 = across * (1 - closedScale);
    transform.m42 = side * (1 - closedScale);
    return transform;
}

lightmorph::Rect EditMenuInteraction::frame() {
    const auto window = view()->window();
    anchor_ = anchor();
    const auto bounds = window->bounds();
    const auto safe = window->safeAreaInsets();
    const auto size = bar_->bounds().size;
    const double left = bounds.origin.x + safe.left + margin;
    const double right = bounds.origin.x + bounds.size.width - safe.right - margin - size.width;
    const double top = bounds.origin.y + safe.top + margin;
    const double bottom = bounds.origin.y + bounds.size.height - safe.bottom - margin - size.height;
    const double above = anchor_.origin.y - size.height - gap;
    const double y = above < top ? anchor_.origin.y + anchor_.size.height + gap : above;
    // The commands are in the middle, without what surrounds them at the end.
    const double x = anchor_.origin.x + (anchor_.size.width - size.width + trailing_) / 2;
    return {
        std::clamp(x, left, std::max(left, right)),
        std::clamp(y, top, std::max(top, bottom)),
        size.width,
        size.height
    };
}
} // namespace morphglass
