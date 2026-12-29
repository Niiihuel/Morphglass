//
//  Created by ktiays on 2026/9/20.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Application/WindowScene.h"
#include "Source/Application/Internal/InputWindow.h"
#include "Source/Interactions/DropInteraction/Internal/DropTracker.h"
#include <set>
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Controllers/SplitViewController/SplitViewController.h"
#include "Morphglass/Controllers/TabBarController/TabBarController.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Application/Application.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Interactions/DragInteraction/DragInteraction.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/Slider/Slider.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace morphglass {
WindowScene::WindowScene() : layer_(std::make_shared<lightmorph::Layer>()) {}

WindowScene::~WindowScene() {
    for (const auto &window : windows_) {
        window->scene_.reset();
        // Clear the scene-derived safe area insets on detachment.
        window->setEnvironmentNeedsUpdate();
        window->outermostLayer()->removeFromSuperlayer();
        try {
            window->endDepartedAnimations();
            window->endAnimations();
        } catch (...) {
            // A completion must not unwind through the destruction of the scene.
        }
    }
}

std::shared_ptr<Responder> WindowScene::nextResponder() const {
    return application_.lock();
}

void WindowScene::setBounds(lightmorph::Rect bounds) {
    if (bounds == layer_->bounds()) {
        return;
    }
    layer_->setBounds(bounds);
    if (inputWindow_) {
        inputWindow_->setFrame(bounds);
    }
    // A window's safe area is the part of the scene's it overlaps.
    for (const auto &window : windows_) {
        if (window->windowScene().get() == this) {
            window->setEnvironmentNeedsUpdate();
        }
    }
}

void WindowScene::setTraitCollection(TraitCollection traits) {
    if (!std::isfinite(traits.displayScale) || traits.displayScale < 0) {
        throw std::invalid_argument("A display scale must be finite and nonnegative");
    }
    if (traits == traitCollection_) {
        return;
    }
    const auto lifetime = shared_from_this();
    traitCollection_ = traits;
    const auto snapshot = windows_;
    for (const auto &window : snapshot) {
        if (window->windowScene().get() == this) {
            window->updateTraitCollection();
        }
    }
}

void WindowScene::setMaximumFramesPerSecond(int framesPerSecond) {
    if (framesPerSecond <= 0) {
        throw std::invalid_argument("The maximum frame rate must be positive");
    }
    maximumFramesPerSecond_ = framesPerSecond;
}

void WindowScene::setSafeAreaInsets(EdgeInsets insets) {
    for (const double inset : {insets.top, insets.left, insets.bottom, insets.right}) {
        if (!std::isfinite(inset) || inset < 0) {
            throw std::invalid_argument("Safe area insets must be finite and nonnegative");
        }
    }
    surfaceInsets_ = insets;
    updateSafeArea();
}

void WindowScene::updateSafeArea() {
    auto insets = surfaceInsets_;
    if (inputWindow_) {
        inputWindow_->setBottom(std::max(keyboardHeight_, surfaceInsets_.bottom));
    }
    insets.bottom = std::max(
        {insets.bottom,
         keyboardHeight_,
         inputWindow_ && inputWindow_->hasContent() ? inputWindow_->coveredHeight() : 0}
    );
    if (insets == safeAreaInsets_) {
        return;
    }
    safeAreaInsets_ = insets;
    // The next layout pass observes the change in each window's subtree.
    for (const auto &window : windows_) {
        if (window->windowScene().get() == this) {
            window->setEnvironmentNeedsUpdate();
            window->setNeedsLayout();
        }
    }
}

void WindowScene::setKeyboardHeight(double height, bool animated) {
    if (!std::isfinite(height) || height < 0) {
        throw std::invalid_argument("A keyboard's height must be finite and nonnegative");
    }
    if (height == keyboardHeight_) {
        return;
    }
    keyboardHeight_ = height;
    layoutForKeyboard(animated);
}

void WindowScene::layoutForKeyboard(bool animated) {
    const auto lifetime = shared_from_this();
    const auto layout = [this] {
        updateSafeArea();
        const auto snapshot = windows_;
        for (const auto &window : snapshot) {
            window->layoutIfNeeded();
        }
    };
    if (animated) {
        View::animateSpring(detail::InputWindow::keyboardResponse, 0, 0, 0, {}, layout);
    } else {
        layout();
    }
}

void WindowScene::updateInputViews(bool animated) {
    std::shared_ptr<View> inputView;
    std::shared_ptr<View> accessory;
    const auto window = keyWindow();
    // A Mac has no keyboard on its screen.
    if (window && traitCollection_.userInterfaceIdiom != UserInterfaceIdiom::Mac) {
        for (auto responder = window->firstResponder(); responder && !(inputView && accessory);
             responder = responder->nextResponder()) {
            inputView = inputView ? inputView : responder->inputView();
            accessory = accessory ? accessory : responder->inputAccessoryView();
        }
    }
    if (!inputWindow_) {
        if (!inputView && !accessory) {
            return;
        }
        inputWindow_ = std::make_shared<detail::InputWindow>();
        View::performWithoutAnimation([this] { inputWindow_->setFrame(layer_->bounds()); });
        inputWindow_->setHidden(false);
        addWindow(inputWindow_);
    }
    if (inputWindow_->setContent(inputView, accessory, animated)) {
        layoutForKeyboard(animated);
    }
}

bool WindowScene::wantsSystemKeyboard() const {
    return textInput() && !(inputWindow_ && inputWindow_->hasInputView());
}

void WindowScene::setDisplayCorners(double radius, lightmorph::Rect displayFrame) {
    if (!std::isfinite(radius) || radius < 0) {
        throw std::invalid_argument("A display corner radius must be finite and nonnegative");
    }
    if (radius == displayCornerRadius_ && displayFrame == displayFrame_) {
        return;
    }
    displayCornerRadius_ = radius;
    displayFrame_ = displayFrame;
    // Corners may be concentric with the display's.
    for (const auto &window : windows_) {
        window->layer()->setNeedsRedraw();
    }
}

StatusBarStyle WindowScene::preferredStatusBarStyle() const {
    const auto window = keyWindow();
    auto controller = window ? window->rootViewController() : nullptr;
    if (!controller) {
        return StatusBarStyle::Default;
    }
    // A sheet or a popover leaves the bar to the page under it.
    auto page = controller;
    bool covers = true;
    for (;;) {
        if (auto presented = controller->presentedViewController()) {
            controller = presented;
            covers = controller->modalPresentationStyle() == PresentationStyle::FullScreen ||
                     controller->modalPresentationCapturesStatusBarAppearance();
        } else if (auto child = controller->childForStatusBarStyle()) {
            controller = child;
        } else {
            break;
        }
        if (covers) {
            page = controller;
        }
    }
    const auto style = page->preferredStatusBarStyle();
    const auto own = page->traitCollection().userInterfaceStyle;
    if (style != StatusBarStyle::Default || own == traitCollection().userInterfaceStyle) {
        return style;
    }
    // The default is that of the page, which may not be the system's.
    return own == UserInterfaceStyle::Dark ? StatusBarStyle::LightContent : StatusBarStyle::DarkContent;
}

void WindowScene::setNeedsStatusBarAppearanceUpdate() {
    if (statusBarAppearanceHandler_) {
        const auto handler = statusBarAppearanceHandler_;
        handler();
    }
}

bool WindowScene::prefersHomeIndicatorAutoHidden() const {
    const auto window = keyWindow();
    auto controller = window ? window->rootViewController() : nullptr;
    if (!controller) {
        return false;
    }
    std::set<const ViewController *> visited;
    while (controller && visited.insert(controller.get()).second) {
        if (auto presented = controller->presentedViewController()) {
            controller = presented;
        } else if (auto child = controller->childForHomeIndicatorAutoHidden()) {
            controller = child;
        } else {
            break;
        }
    }
    return controller ? controller->prefersHomeIndicatorAutoHidden() : false;
}

void WindowScene::setNeedsUpdateOfHomeIndicatorAutoHidden() {
    if (homeIndicatorAutoHiddenHandler_) {
        const auto handler = homeIndicatorAutoHiddenHandler_;
        handler();
    }
}

void WindowScene::addWindow(std::shared_ptr<Window> window) {
    if (!window || window->superview()) {
        throw std::invalid_argument("A scene requires a detached window");
    }
    if (window->windowScene().get() == this) {
        return;
    }
    if (window->windowScene()) {
        throw std::invalid_argument("Remove the window from its previous scene first");
    }
    const auto self = std::static_pointer_cast<WindowScene>(shared_from_this());
    windows_.push_back(window);
    window->scene_ = self;
    window->setEnvironmentNeedsUpdate();
    orderWindows();
    window->updateTraitCollection();
}

void WindowScene::removeWindow(const std::shared_ptr<Window> &window) {
    if (!window || window->windowScene().get() != this) {
        return;
    }
    const auto retained = window;
    window->resignKeyWindow();
    window->scene_.reset();
    window->setEnvironmentNeedsUpdate();
    std::erase(windows_, window);
    std::erase_if(captures_, [&](const auto &entry) { return entry.second.lock() == window; });
    window->outermostLayer()->removeFromSuperlayer();
    window->eventDispatcher()->cancelAllPointers();
    window->endDepartedAnimations();
    window->endAnimations();
}

void WindowScene::orderWindows() {
    std::stable_sort(windows_.begin(), windows_.end(), [](const auto &a, const auto &b) {
        return a->windowLevel() < b->windowLevel();
    });
    const auto snapshot = windows_;
    for (const auto &window : snapshot) {
        layer_->addSublayer(window->outermostLayer());
    }
}

std::shared_ptr<Window> WindowScene::windowAt(lightmorph::Point location) {
    const auto snapshot = windows_;
    for (auto it = snapshot.rbegin(); it != snapshot.rend(); ++it) {
        const auto &window = *it;
        window->layoutIfNeeded();
        auto local = window->convertPointFromSuperview(location);
        if (window->windowScene().get() == this && local && window->hitTest(*local)) {
            return window;
        }
    }
    return nullptr;
}

void WindowScene::sendEvent(const TouchesFrame &frame) {
    if (!std::isfinite(frame.timestamp)) {
        throw std::invalid_argument("Touch input must be finite");
    }
    for (const auto &contact : frame.contacts) {
        if (!std::isfinite(contact.location.x) || !std::isfinite(contact.location.y)) {
            throw std::invalid_argument("Touch input must be finite");
        }
    }
    const auto lifetime = shared_from_this();
    // The windows holding a touch before this frame, which receive a frame even without contacts so that
    // their missing contacts end.
    std::vector<std::shared_ptr<Window>> windows;
    const auto addWindow = [&](const std::shared_ptr<Window> &window) {
        if (std::find(windows.begin(), windows.end(), window) == windows.end()) {
            windows.push_back(window);
        }
    };
    for (const auto &[identifier, weak] : captures_) {
        if (auto window = weak.lock()) {
            addWindow(window);
        }
    }
    std::vector<std::pair<std::shared_ptr<Window>, TouchContact>> routed;
    for (const auto &contact : frame.contacts) {
        if (contact.kind == PointerKind::IndirectPointer) {
            lastHoverFrame_.location = contact.location;
        }
        std::shared_ptr<Window> window;
        if (contact.phase == PointerPhase::Began) {
            if (auto it = captures_.find(contact.identifier); it != captures_.end()) {
                auto previous = it->second.lock();
                captures_.erase(it);
                if (previous) {
                    previous->eventDispatcher()->cancelPointer(contact.identifier);
                }
            }
            window = windowAt(contact.location);
            if (window) {
                captures_[contact.identifier] = window;
            }
        } else if (auto it = captures_.find(contact.identifier); it != captures_.end()) {
            window = it->second.lock();
            if (contact.phase == PointerPhase::Ended || contact.phase == PointerPhase::Cancelled) {
                captures_.erase(it);
            }
        }
        if (!window) {
            continue;
        }
        auto local = window->convertPointFromSuperview(contact.location);
        if (window->windowScene().get() != this || window->isHidden() || !local) {
            captures_.erase(contact.identifier);
            window->eventDispatcher()->cancelPointer(contact.identifier);
            continue;
        }
        addWindow(window);
        auto converted = contact;
        converted.location = *local;
        routed.push_back({window, converted});
    }
    // A capture whose contact is missing from the frame has lifted.
    std::set<uint64_t> present;
    for (const auto &contact : frame.contacts) {
        present.insert(contact.identifier);
    }
    std::erase_if(captures_, [&](const auto &entry) { return !present.contains(entry.first); });
    // Dispatch the event to each affected window in scene stacking order.
    const auto snapshot = windows_;
    std::stable_sort(windows.begin(), windows.end(), [&](const auto &a, const auto &b) {
        return std::find(snapshot.begin(), snapshot.end(), a) <
               std::find(snapshot.begin(), snapshot.end(), b);
    });
    for (const auto &window : windows) {
        if (window->windowScene().get() != this) {
            continue;
        }
        TouchesFrame local;
        local.timestamp = frame.timestamp;
        // The event's buttons and modifier keys are the frame's in every window.
        local.buttonMask = frame.buttonMask;
        local.modifierFlags = frame.modifierFlags;
        for (const auto &[target, contact] : routed) {
            if (target == window) {
                local.contacts.push_back(contact);
            }
        }
        window->sendEvent(local);
    }
}

namespace {
// Where a press of what has the focus goes: its middle, or its caret while it takes text.
std::optional<lightmorph::Point> focusedPoint(Window &window) {
    const auto view = window.focusSystem().focusedView();
    if (!view) {
        return std::nullopt;
    }
    const auto *input = view->isFirstResponder() ? dynamic_cast<const TextInput *>(view.get()) : nullptr;
    // Of a row of choices, the one that the arrows have gone to.
    const auto effect = input ? std::nullopt : view->focusEffect();
    // What it shows its focus around is not what a press is for.
    const auto part =
        effect && effect->part && effect->part->isDescendantOfView(view) ? effect->part : nullptr;
    const auto rect = input ? input->caretRect() : part ? effect->rect : view->bounds();
    const auto point =
        (part ? part : view)
            ->convertPointToView(
                {rect.origin.x + rect.size.width / 2, rect.origin.y + rect.size.height / 2}, window.window()
            );
    return point ? window.convertPointToSuperview(*point) : std::nullopt;
}
} // namespace

void WindowScene::sendPointer(
    lightmorph::Point location, PointerKind kind, EventButtonMask buttons, PointerPhase phase
) {
    TouchContact contact;
    contact.identifier = std::numeric_limits<uint64_t>::max();
    contact.kind = kind;
    contact.location = location;
    contact.phase = phase;
    // The pointer itself has not moved.
    const auto pointer = lastHoverFrame_.location;
    TouchesFrame frame;
    frame.timestamp = currentMediaTime().value_or(0);
    frame.contacts = {contact};
    frame.buttonMask = phase == PointerPhase::Began ? buttons : EventButtonMask::None;
    sendEvent(frame);
    lastHoverFrame_.location = pointer;
}

// As a secondary click on what has the focus would.
bool WindowScene::openContextMenu(const std::shared_ptr<Window> &window) {
    const auto location = focusedPoint(*window);
    if (!location) {
        return false;
    }
    sendPointer(*location, PointerKind::Mouse, EventButtonMask::Secondary, PointerPhase::Began);
    sendPointer(*location, PointerKind::Mouse, EventButtonMask::Secondary, PointerPhase::Ended);
    return true;
}

bool WindowScene::dispatchKey(KeyEvent event) {
    const auto lifetime = shared_from_this();
    auto window = keyWindow();
    if (!window || window->isHidden()) {
        return false;
    }
    auto &focus = window->focusSystem();
    const bool television = traitCollection_.userInterfaceIdiom == UserInterfaceIdiom::TV;
    if (remotePress_ && (event.pressed ? !event.repeats : event.key == Key::Return)) {
        const auto phase = event.pressed ? PointerPhase::Cancelled : PointerPhase::Ended;
        focus.setPressed(false);
        sendPointer(
            *std::exchange(remotePress_, std::nullopt), PointerKind::Touch, EventButtonMask::None, phase
        );
        if (!event.pressed) {
            return true;
        }
    }
    if (television && event.key == Key::Return && !focus.responderTakesKeys() &&
        !std::dynamic_pointer_cast<TextInput>(window->firstResponder())) {
        if (event.pressed && !event.repeats) {
            focus.updateFocusIfNeeded();
            remotePress_ = focusedPoint(*window);
            if (remotePress_) {
                focus.setPressed(true);
                sendPointer(*remotePress_, PointerKind::Touch, EventButtonMask::None, PointerPhase::Began);
                return true;
            }
        } else if (remotePress_) {
            return true;
        }
    }
    if (window->eventDispatcher()->dispatchKey(event)) {
        return true;
    }
    if (!event.pressed || (event.modifiers & (ControlModifier | Option | Command)) != 0) {
        return false;
    }
    switch (event.key) {
        case Key::Tab:
            return focus.moveFocus(
                (event.modifiers & Shift) != 0 ? FocusHeading::Previous : FocusHeading::Next
            );
        case Key::Up:
            return focus.moveFocus(FocusHeading::Up);
        case Key::Down:
            return focus.moveFocus(FocusHeading::Down);
        case Key::Left:
            return focus.moveFocus(FocusHeading::Left);
        case Key::Right:
            return focus.moveFocus(FocusHeading::Right);
        case Key::Menu:
            return openContextMenu(window);
        case Key::Escape:
            return television && !event.repeats && leavePage();
        default:
            return false;
    }
}

bool WindowScene::goBack() {
    const auto lifetime = shared_from_this();
    const bool handled = dispatchKey({.key = Key::Escape});
    dispatchKey({.key = Key::Escape, .pressed = false});
    return handled || leavePage();
}

bool WindowScene::leavePage() {
    const auto window = keyWindow();
    const auto root = window ? window->rootViewController() : nullptr;
    if (!root) {
        return false;
    }
    auto front = root;
    while (front->presentedViewController()) {
        front = front->presentedViewController();
    }
    // What is presented may have pages of its own.
    std::shared_ptr<TabBarController> tabs;
    auto content = front;
    while (const auto next = std::dynamic_pointer_cast<TabBarController>(content)) {
        tabs = next;
        content = tabs->selectedViewController();
    }
    if (const auto split = std::dynamic_pointer_cast<SplitViewController>(content)) {
        content = split->navigationController(
            split->isCollapsed() ? SplitViewController::Column::Primary
                                 : SplitViewController::Column::Secondary
        );
    }
    const auto navigation = std::dynamic_pointer_cast<NavigationController>(content);
    if (navigation && navigation->viewControllers().size() > 1) {
        if (!navigation->isTransitioning()) {
            (void)navigation->popViewController(true);
        }
        return true;
    }
    if (front != root) {
        if (!front->isModalInPresentation() && !front->isBeingDismissed() && !front->isBeingPresented()) {
            front->dismiss(true);
        }
        return true;
    }
    if (tabs && traitCollection_.userInterfaceIdiom == UserInterfaceIdiom::TV) {
        const auto bar = tabs->tabBar();
        const auto focused = window->focusSystem().focusedView();
        if ((focused && focused->isDescendantOfView(bar)) || !window->focusSystem().focus(bar)) {
            return false;
        }
        tabs->scrollToTabBar();
        return true;
    }
    return false;
}

std::shared_ptr<TextInput> WindowScene::textInput() const {
    const auto window = keyWindow();
    const auto input = window ? std::dynamic_pointer_cast<TextInput>(window->firstResponder()) : nullptr;
    return input && input->isEditable() ? input : nullptr;
}

bool WindowScene::hasTextInputAt(lightmorph::Point location) {
    const auto window = windowAt(location);
    const auto point = window ? window->convertPointFromSuperview(location) : std::nullopt;
    const auto hit = point ? window->hitTest(*point) : nullptr;
    return std::dynamic_pointer_cast<TextInput>(hit) && hit->canBecomeFirstResponder();
}

bool WindowScene::hasPointerDragScrollingAt(lightmorph::Point location) {
    const auto window = windowAt(location);
    const auto point = window ? window->convertPointFromSuperview(location) : std::nullopt;
    for (auto view = point ? window->hitTest(*point) : nullptr; view; view = view->superview()) {
        const auto scroll = std::dynamic_pointer_cast<ScrollView>(view);
        if (scroll && scroll->supportsPointerDragScrolling()) {
            // What only bounces stays where it is.
            const auto inset = scroll->adjustedContentInset();
            const auto content = scroll->contentSize();
            const auto size = scroll->bounds().size;
            return content.width + inset.left_ + inset.right_ > size.width + 0.5 ||
                   content.height + inset.top_ + inset.bottom_ > size.height + 0.5;
        }
    }
    return false;
}

bool WindowScene::prefersPointerAt(lightmorph::Point location) {
    if (hasTextInputAt(location)) {
        return true;
    }
    const auto window = windowAt(location);
    const auto point = window ? window->convertPointFromSuperview(location) : std::nullopt;
    for (auto view = point ? window->hitTest(*point) : nullptr; view; view = view->superview()) {
        if (std::dynamic_pointer_cast<Slider>(view)) {
            return true;
        }
        for (const auto &interaction : view->interactions()) {
            const auto drag = std::dynamic_pointer_cast<DragInteraction>(interaction);
            if (drag && drag->isEnabled()) {
                return true;
            }
        }
    }
    return false;
}

// Route a scroll sequence to the hit-tested window when the sequence begins (MayBegin or Began)
// and keep targeting that window until it ends, is cancelled, or an unphased scroll arrives.
void WindowScene::dispatchScroll(ScrollFrame frame) {
    if (!std::isfinite(frame.location.x) || !std::isfinite(frame.location.y) ||
        !std::isfinite(frame.delta.x) || !std::isfinite(frame.delta.y) || !std::isfinite(frame.timestamp)) {
        throw std::invalid_argument("Scroll input must be finite");
    }
    const auto lifetime = shared_from_this();
    auto window = scrollWindow_.lock();
    if (frame.phase == InputPhase::MayBegin || frame.phase == InputPhase::None || !window) {
        window = windowAt(frame.location);
        scrollWindow_ = window;
    }
    if (frame.phase == InputPhase::Ended || frame.phase == InputPhase::Cancelled ||
        frame.phase == InputPhase::None) {
        scrollWindow_.reset();
    }
    if (window && window->windowScene().get() == this && !window->isHidden()) {
        if (auto point = window->convertPointFromSuperview(frame.location)) {
            frame.location = *point;
            window->eventDispatcher()->dispatchScroll(frame);
        }
    }
}

// The window under the location when a transform sequence begins keeps it until its event ends.
void WindowScene::dispatchTransform(TransformFrame frame) {
    if (!std::isfinite(frame.location.x) || !std::isfinite(frame.location.y) ||
        !std::isfinite(frame.timestamp)) {
        throw std::invalid_argument("Transform input must be finite");
    }
    const auto lifetime = shared_from_this();
    auto window = transformWindow_.lock();
    if (!window) {
        window = windowAt(frame.location);
        transformWindow_ = window;
    }
    if (window && window->windowScene().get() == this && !window->isHidden()) {
        if (auto point = window->convertPointFromSuperview(frame.location)) {
            frame.location = *point;
            window->eventDispatcher()->dispatchTransform(frame);
        }
        const auto phase = window->eventDispatcher()->transformEvent()->phase();
        if (phase == TransformPhase::None || phase == TransformPhase::Ended ||
            phase == TransformPhase::Cancelled) {
            transformWindow_.reset();
        }
    } else {
        transformWindow_.reset();
    }
}

void WindowScene::dispatchHover(HoverFrame event) {
    if (!std::isfinite(event.location.x) || !std::isfinite(event.location.y)) {
        throw std::invalid_argument("Hover input must be finite");
    }
    const auto lifetime = shared_from_this();
    lastHoverFrame_ = event;
    auto window = event.exited ? nullptr : windowAt(event.location);
    auto previous = hoveredWindow_.lock();
    hoveredWindow_ = window;
    if (previous && previous != window) {
        auto exit = event;
        exit.exited = true;
        if (auto local = previous->convertPointFromSuperview(event.location)) {
            exit.location = *local;
        }
        previous->eventDispatcher()->dispatchHover(exit);
    }
    // An exit callback can disable pointer input or move hover to another window.
    if (window && hoveredWindow_.lock() == window) {
        if (auto local = window->convertPointFromSuperview(event.location)) {
            event.location = *local;
            window->eventDispatcher()->dispatchHover(event);
        }
    }
}

void WindowScene::contentDidScroll() {
    contentScrolled_ = true;
}

DropOperation WindowScene::dispatchDrag(lightmorph::Point location, std::vector<DragItem> items) {
    if (!std::isfinite(location.x) || !std::isfinite(location.y)) {
        throw std::invalid_argument("Drag input must be finite");
    }
    const auto lifetime = shared_from_this();
    if (!drop_) {
        drop_ = std::make_shared<detail::DropTracker>(
            std::make_shared<DragSession>(std::vector<DragItem>{}, false, false)
        );
    }
    if (!items.empty()) {
        drop_->session()->items_ = std::move(items);
    }
    const auto drop = drop_;
    const auto window = windowAt(location);
    return drop->move(
        window, window ? window->convertPointFromSuperview(location).value_or(location) : location
    );
}

bool WindowScene::dispatchDrop(lightmorph::Point location, std::vector<DragItem> items) {
    dispatchDrag(location, std::move(items));
    const auto drop = std::exchange(drop_, nullptr);
    if (!drop) {
        return false;
    }
    const auto target = drop->target();
    const bool performed = drop->drop() != DropOperation::Cancel;
    if (const auto delegate = performed ? target->delegate() : nullptr) {
        delegate->concludeDrop(*target, *drop->session());
    }
    drop->end();
    return performed;
}

void WindowScene::cancelDrag() {
    if (const auto drop = std::exchange(drop_, nullptr)) {
        const auto lifetime = shared_from_this();
        drop->move(nullptr, {});
        drop->end();
    }
}

void WindowScene::setPointerLocked(bool locked) {
    const auto lifetime = shared_from_this();
    pointerLocked_ = locked;
    for (const auto &window : windows()) {
        window->eventDispatcher()->setPointerLocked(locked);
    }
}

void WindowScene::setPrefersPointerLocked(bool prefers) {
    if (prefersPointerLocked_ == prefers) {
        return;
    }
    prefersPointerLocked_ = prefers;
    if (pointerLockRequestHandler_) {
        pointerLockRequestHandler_(prefers);
    }
}

void WindowScene::setPrefersDrawnPointer(bool prefers) {
    if (prefersDrawnPointer_ == prefers) {
        return;
    }
    prefersDrawnPointer_ = prefers;
    if (drawnPointerRequestHandler_) {
        drawnPointerRequestHandler_(prefers);
    }
}

void WindowScene::setDrawsPointer(bool draws) {
    if (drawsPointer_ == draws) {
        return;
    }
    const auto lifetime = shared_from_this();
    drawsPointer_ = draws;
    // Pointer interactions take part only while the pointer is drawn: the next hover enters them again.
    if (!hoveredWindow_.expired()) {
        auto exit = lastHoverFrame_;
        exit.exited = true;
        exit.timestamp = currentMediaTime().value_or(exit.timestamp);
        dispatchHover(exit);
    }
    for (const auto &window : windows()) {
        window->eventDispatcher()->updateDrawnPointer();
    }
}

void WindowScene::cancelAllPointers() {
    const auto lifetime = shared_from_this();
    captures_.clear();
    scrollWindow_.reset();
    transformWindow_.reset();
    const auto snapshot = windows_;
    for (const auto &window : snapshot) {
        window->eventDispatcher()->cancelAllPointers();
    }
}

std::shared_ptr<UpdateLink> WindowScene::createUpdateLink(UpdateLink::Callback callback) {
    if (!callback) {
        throw std::invalid_argument("An update link requires a callback");
    }
    auto link = std::shared_ptr<UpdateLink>(new UpdateLink(std::move(callback)));
    updateLinks_.push_back(link);
    return link;
}

void WindowScene::update(double timestamp) {
    update(UpdateInfo{timestamp, timestamp});
}

void WindowScene::update(const UpdateInfo &info) {
    if (!std::isfinite(info.timestamp) || !std::isfinite(info.targetTimestamp) ||
        info.targetTimestamp < info.timestamp) {
        throw std::invalid_argument("Display update times must be finite and ordered");
    }
    if (updating_) {
        return;
    }
    const auto lifetime = shared_from_this();
    updating_ = true;

    struct Guard {
        bool &value;

        ~Guard() {
            value = false;
        }
    } guard{updating_};

    // The view that was being typed in may have left its window.
    if (inputWindow_ && inputWindow_->hasContent()) {
        updateInputViews();
    }
    const double timestamp = info.targetTimestamp;
    std::erase_if(updateLinks_, [](const auto &link) { return link.expired(); });
    const auto links = updateLinks_;
    for (const auto &entry : links) {
        if (auto link = entry.lock(); link && link->isEnabled()) {
            link->callback_(info);
        }
    }

    const auto snapshot = windows_;
    for (const auto &window : snapshot) {
        if (window->windowScene().get() == this) {
            window->eventDispatcher()->update(timestamp);
            window->focusSystem().updateFocusIfNeeded();
        }
    }
    if (std::exchange(contentScrolled_, false) && !hoveredWindow_.expired() && captures_.empty()) {
        auto frame = lastHoverFrame_;
        frame.timestamp = timestamp;
        dispatchHover(frame);
    }
    std::erase_if(captures_, [&](const auto &entry) {
        auto window = entry.second.lock();
        return !window || window->windowScene().get() != this || window->isHidden();
    });
}

bool WindowScene::hasPendingUpdates() const {
    return hasPendingUpdatesBesidesTimers() || pendingTimerDate();
}

std::optional<double> WindowScene::pendingTimerDate() const {
    if (hasPendingUpdatesBesidesTimers()) {
        return std::nullopt;
    }
    std::optional<double> date;
    for (const auto &window : windows_) {
        if (const auto next = window->eventDispatcher()->nextTimerFireDate()) {
            date = std::min(date.value_or(*next), *next);
        }
    }
    return date;
}

bool WindowScene::hasPendingUpdatesBesidesTimers() const {
    for (const auto &entry : updateLinks_) {
        if (auto link = entry.lock(); link && link->isEnabled()) {
            return true;
        }
    }
    // An attached recognizer needs the display updates only while its state advances with time (a hover
    // resting on a control does not); other gesture work requests an update when it is left
    // (GestureNodeCoordinator::setUpdateRequestHandler).
    for (const auto &window : windows_) {
        const auto &dispatcher = window->eventDispatcher();
        if (window->hasPendingAnimations() || dispatcher->hasGesturesAdvancingWithTime()) {
            return true;
        }
    }
    return false;
}

bool WindowScene::hasPendingGestures() const {
    for (const auto &window : windows_) {
        if (window->eventDispatcher()->hasPendingGestures()) {
            return true;
        }
    }
    return false;
}
} // namespace morphglass
