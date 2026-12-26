//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Interactions/EditMenuInteraction/EditMenuInteraction.h"
#include "UiUi/Application/Window.h"
#include "UiUi/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "UiUi/Menus/Action/Action.h"
#include "UiUi/Menus/Menu/Menu.h"
#include "UiUi/Views/Button/Button.h"
#include "UiUi/Views/VisualEffectView/VisualEffectView.h"
#include "UiUi/VisualEffects/GlassEffect.h"
#include <algorithm>
#include <cmath>

namespace uiui {
namespace {
constexpr double barHeight = 44;
constexpr double itemHeight = 38;
constexpr double barPadding = 6;
constexpr double margin = 6;
constexpr double gap = 14;
constexpr double closedScale = 0.9;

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
            bar->setTransform(ipr::Transform3D::scale(closedScale, closedScale));
        });
        View::animateSpring(0.3, 0, 0, 0, {}, [&] {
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
        View::animateSpring(0.3, 0, 0, 0, {}, place);
    } else {
        place();
    }
}

bool EditMenuInteraction::shouldReceiveTouch(const GestureRecognizer &, const Touch &touch) {
    const auto hit = touch.view();
    return bar_ && hit && hit != bar_ && !hit->isDescendantOfView(bar_);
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
    const double available =
        std::max(1.0, window->bounds().size.width - safe.left - safe.right - 2 * margin - 2 * barPadding);
    const auto weak = std::weak_ptr(std::static_pointer_cast<EditMenuInteraction>(shared_from_this()));
    std::vector<std::shared_ptr<Button>> buttons;
    std::vector<double> widths;
    double width = 0;
    const auto add = [&](const std::shared_ptr<Button> &button) {
        button->setTitleColor(Color::label());
        button->setTintColor(Color::label());
        button->setTitleFontSize(15);
        widths.push_back(std::max(itemHeight, std::ceil(button->sizeThatFits({}).width) + 16));
        width += widths.back();
        buttons.push_back(button);
    };
    for (const auto &element : elements) {
        auto button = std::make_shared<Button>(ButtonType::System);
        if (element->title().empty()) {
            button->setImage(element->image());
        } else {
            button->setTitle(element->title());
        }
        if (const auto inner = std::dynamic_pointer_cast<Menu>(element)) {
            button->setMenu(inner);
            button->setShowsMenuAsPrimaryAction(true);
        } else {
            button->setEnabled(element->canBeHighlighted());
            button->setAction([weak, element](const auto &) {
                if (const auto self = weak.lock()) {
                    self->perform(element);
                }
            });
        }
        add(button);
    }
    if (width > available) {
        auto more = std::make_shared<Button>(ButtonType::System);
        more->setImage(Image::systemNamed("chevron.forward"));
        more->setMenu(menu);
        more->setShowsMenuAsPrimaryAction(true);
        more->layer()->setName("EditMenuMore");
        add(more);
        // The last ones before it leave until it fits.
        while (width > available && buttons.size() > 2) {
            const auto index = buttons.size() - 2;
            width -= widths[index];
            buttons.erase(buttons.begin() + static_cast<std::ptrdiff_t>(index));
            widths.erase(widths.begin() + static_cast<std::ptrdiff_t>(index));
        }
    }
    bar_ = std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(GlassEffectStyle::Regular));
    bar_->layer()->setName("EditMenu");
    bar_->setContinuousCornerRadius(barHeight / 2);
    bar_->setBounds({0, 0, width + 2 * barPadding, barHeight});
    const bool reversed =
        owner->effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    double x = barPadding;
    for (size_t index = 0; index < buttons.size(); ++index) {
        const double left = reversed ? width + 2 * barPadding - x - widths[index] : x;
        buttons[index]->setFrame({left, (barHeight - itemHeight) / 2, widths[index], itemHeight});
        bar_->contentView()->addSubview(buttons[index]);
        x += widths[index];
    }
    updateVisibleMenuPosition();
    window->addSubview(bar_);
    outside_ = std::make_shared<TapGestureRecognizer>();
    outside_->setCancelsTouchesInView(false);
    outside_->setSimultaneousRecognition([](const auto &) { return true; });
    outside_->setDelegate(std::static_pointer_cast<EditMenuInteraction>(shared_from_this()));
    outside_->addTarget(
        std::static_pointer_cast<EditMenuInteraction>(shared_from_this()), &EditMenuInteraction::dismissMenu
    );
    window->addGestureRecognizer(outside_);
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
    if (const auto host = outside_->view()) {
        host->removeGestureRecognizer(outside_);
        std::static_pointer_cast<Window>(host)->setKeyCommand(this, {});
    }
    outside_.reset();
    const auto bar = std::exchange(bar_, nullptr);
    if (!animated) {
        bar->removeFromSuperview();
        return;
    }
    bar->setUserInteractionEnabled(false);
    View::animateSpring(
        0.25,
        0,
        0,
        0,
        {},
        [&] {
            bar->setAlpha(0);
            bar->setTransform(ipr::Transform3D::scale(closedScale, closedScale));
        },
        [bar](bool) { bar->removeFromSuperview(); }
    );
}

void EditMenuInteraction::perform(const std::shared_ptr<MenuElement> &element) {
    const auto lifetime = shared_from_this();
    const auto action = std::static_pointer_cast<Action>(element);
    if (!action->keepsMenuPresented()) {
        dismissMenu();
    }
    action->performWithSender(view());
}

ipr::Rect EditMenuInteraction::frame() const {
    const auto owner = view();
    const auto window = owner->window();
    const auto delegate = delegate_.lock();
    const auto target =
        delegate
            ? delegate->targetRectForConfiguration(const_cast<EditMenuInteraction &>(*this), configuration_)
            : std::nullopt;
    const auto anchor =
        target.value_or(ipr::Rect{configuration_.sourcePoint.x, configuration_.sourcePoint.y, 0, 0});
    const auto origin = owner->convertPointToView(anchor.origin, window).value_or(anchor.origin);
    const auto bounds = window->bounds();
    const auto safe = window->safeAreaInsets();
    const auto size = bar_->bounds().size;
    const double left = bounds.origin.x + safe.left + margin;
    const double right = bounds.origin.x + bounds.size.width - safe.right - margin - size.width;
    const double top = bounds.origin.y + safe.top + margin;
    const double bottom = bounds.origin.y + bounds.size.height - safe.bottom - margin - size.height;
    const double above = origin.y - size.height - gap;
    const double y = above < top ? origin.y + anchor.size.height + gap : above;
    return {
        std::clamp(origin.x + (anchor.size.width - size.width) / 2, left, std::max(left, right)),
        std::clamp(y, top, std::max(top, bottom)),
        size.width,
        size.height
    };
}
} // namespace uiui
