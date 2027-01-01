//
//  Created by ktiays on 2026/9/20.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Events/KeyCommand/KeyCommand.h"
#include "Morphglass/Views/View/View.h"
#include <map>
#include <optional>
#include <set>
#include <string>

namespace morphglass {
class EventDispatcher;
class ScrollView;
class WindowScene;
class ViewController;

class Window : public View {
    public:
    static constexpr double NormalLevel = 0;
    static constexpr double AlertLevel = 2000;
    Window();

    ~Window() override;

    std::shared_ptr<Window> window() const override;

    std::shared_ptr<Responder> nextResponder() const override;

    std::shared_ptr<UndoManager> undoManager() override;

    // Windows are root containers.
    std::shared_ptr<View> parentGestureRecognizerContainer() const override;

    std::shared_ptr<WindowScene> windowScene() const {
        return scene_.lock();
    }

    double windowLevel() const {
        return level_;
    }

    void setWindowLevel(double level);

    // The exclusive-touch view that holds the window's touches (View::setExclusiveTouch), until they end.
    std::shared_ptr<View> exclusiveTouchView() const;

    // The `BackdropSourceView` that the glass of a transparent window takes what is behind it from, its menus
    // included. Glass that was given a group of its own keeps it.
    void setBackdropGroupName(std::optional<std::string> name);

    const std::optional<std::string> &backdropGroupName() const {
        return backdropGroupName_;
    }

    bool isKeyWindow() const;

    void makeKeyWindow();

    void makeKeyAndVisible();

    void resignKeyWindow();

    void setHidden(bool hidden) override;

    std::shared_ptr<Responder> firstResponder() const;

    // A shortcut of something that is over the window for a while, such as an edit menu, until it is
    // given none.
    void setKeyCommand(const void *owner, std::optional<KeyCommand> command);

    std::vector<KeyCommand> keyCommands() const override;

    // What the keyboard acts on, and how Tab and the arrows move it.
    FocusSystem &focusSystem() {
        return focusSystem_;
    }

    std::shared_ptr<EventDispatcher> eventDispatcher();

    // One digitizer frame of the touches this window receives, in window coordinates: the window's touches
    // event is updated and delivered to its gesture recognizers and views.
    virtual void sendEvent(const TouchesFrame &frame);

    // The window's touches continue into `overrideHitTestedView`, a view of this window, or into the views
    // hit-tested at their locations when it is null (EventDispatcher::performTouchContinuation).
    void performTouchContinuation(const std::shared_ptr<View> &overrideHitTestedView);

    void setRootViewController(std::shared_ptr<ViewController> controller);

    std::shared_ptr<ViewController> rootViewController() const {
        return controller_;
    }

    // A view a status bar tap may reach, usually a scroll view. The window keeps it weakly.
    void registerScrollToTopView(const std::shared_ptr<View> &view);

    // The status bar's tap at `location` (window coordinates) scrolls the first eligible registered view
    // to its top. Returns whether one scrolled.
    bool scrollToTopViewsUnderScreenPointIfNecessary(lightmorph::Point location);

    protected:
    void layoutSubviews() override;

    bool advanceAnimations(double timestamp) override;

    private:
    friend class Responder;
    friend class WindowScene;
    friend class View;

    // A view with a corner configuration that changed, whose corners are worked out once everything is in its
    // place.
    void addCornerView(const std::shared_ptr<View> &view);

    void updateCornerViews();

    // Animating views that left the window. The next frame ends the animations of those that have no window
    // by then, and not at once, as a view goes to another place by leaving first.
    void addDepartedView(const std::shared_ptr<View> &view);

    void endDepartedAnimations();

    bool setFirstResponder(const std::shared_ptr<Responder> &responder);

    // The views above the first responder: once one of them leaves the window, it is no longer the first.
    void recordFocusAncestry(const std::shared_ptr<Responder> &responder);

    std::weak_ptr<WindowScene> scene_;
    std::optional<std::string> backdropGroupName_;
    std::weak_ptr<Responder> firstResponder_;
    std::map<const void *, KeyCommand> keyCommands_;
    std::vector<std::pair<std::weak_ptr<View>, uint64_t>> focusAncestry_;
    std::shared_ptr<EventDispatcher> dispatcher_;
    std::shared_ptr<UndoManager> undoManager_;
    std::shared_ptr<ViewController> controller_;
    std::vector<std::weak_ptr<View>> scrollToTopViews_;
    using WeakViews = std::set<std::weak_ptr<View>, std::owner_less<>>;
    WeakViews cornerViews_;
    // Those whose corners follow the views around them too.
    WeakViews concentricViews_;
    std::vector<std::weak_ptr<View>> departedViews_;
    FocusSystem focusSystem_{*this};
    double level_ = NormalLevel;
    bool changingFirstResponder_ = false;
};
} // namespace morphglass
