//
//  Created by ktiays on 2026/9/20.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Interactions/DragSession/DragSession.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Controllers/Transition/TransitionTypes.h"
#include <functional>
#include <optional>
#include <unordered_map>
#include "Morphglass/Animation/UpdateLink/UpdateLink.h"
#include "Morphglass/Feedback/FeedbackGenerator/FeedbackPerformer.h"
#include "Morphglass/Text/TextInput/TextInput.h"

namespace morphglass {
namespace detail {
class InputWindow;
}

class Application;

// A host surface owns one scene. Windows have independent view and gesture hierarchies.
class WindowScene : public Responder {
    public:
    WindowScene();

    ~WindowScene() override;

    std::shared_ptr<lightmorph::Layer> layer() const {
        return layer_;
    }

    std::vector<std::shared_ptr<Window>> windows() const {
        return windows_;
    }

    void addWindow(std::shared_ptr<Window> window);

    void removeWindow(const std::shared_ptr<Window> &window);

    std::shared_ptr<Window> keyWindow() const {
        return keyWindow_.lock();
    }

    std::shared_ptr<Responder> nextResponder() const override;

    void setBounds(lightmorph::Rect bounds);

    // The traits of the host surface (appearance, contrast, display scale, and related
    // environment traits). Hosts set them from the platform; every window inherits them.
    const TraitCollection &traitCollection() const {
        return traitCollection_;
    }

    void setTraitCollection(TraitCollection traits);

    // The insets of the host surface obscured by system bars, rounded corners, sensor housings, and the
    // keyboard with the views that go with it. Each window's safe area is the portion of these insets it
    // overlaps.
    const EdgeInsets &safeAreaInsets() const {
        return safeAreaInsets_;
    }

    // Those of the platform but the keyboard's, set by the host.
    void setSafeAreaInsets(EdgeInsets insets);

    // How much of the bottom the system's keyboard covers, set by the host. When animated, the page goes
    // along with an iPhone's keyboard; a host that is told of every step of the way does not need it.
    double keyboardHeight() const {
        return keyboardHeight_;
    }

    void setKeyboardHeight(double height, bool animated = false);

    // Whether the text being typed wants the system's keyboard and not one of the application's
    // (Responder::inputView).
    bool wantsSystemKeyboard() const;

    // The maximum frames per second supported by the host's display. Hosts set it from the
    // platform; defaults to 60.
    int maximumFramesPerSecond() const {
        return maximumFramesPerSecond_;
    }

    void setMaximumFramesPerSecond(int framesPerSecond);

    // The host's monotonic clock in the timebase of event and update timestamps (when an event is
    // handled rather than when it occurred). Empty when the host supplies no clock (a headless
    // scene); callers then use the event's timestamp.
    std::optional<double> currentMediaTime() const {
        return mediaTimeSource_ ? std::optional<double>(mediaTimeSource_()) : std::nullopt;
    }

    void setMediaTimeSource(std::function<double()> source) {
        mediaTimeSource_ = std::move(source);
    }

    // The corner radius of the display the host surface is on. Hosts set it from the platform;
    // zero means square display corners.
    double displayCornerRadius() const {
        return displayCornerRadius_;
    }

    // The display's rectangle in the scene's coordinates. The host surface need not fill its
    // display; the display's rounded corners sit at this rectangle's corners. An empty rectangle
    // means the scene fills the display.
    lightmorph::Rect displayFrame() const {
        return displayFrame_;
    }

    void setDisplayCorners(double radius, lightmorph::Rect displayFrame);

    // The status bar style of the key window's root controller, resolved through the topmost
    // presented controller and any child controller designated to control status bar appearance.
    StatusBarStyle preferredStatusBarStyle() const;

    // Tells the host to read the status bar style again.
    void setNeedsStatusBarAppearanceUpdate();

    // The host's handler for status bar appearance updates.
    void setStatusBarAppearanceHandler(std::function<void()> handler) {
        statusBarAppearanceHandler_ = std::move(handler);
    }

    // Resolves prefersHomeIndicatorAutoHidden through keyWindow's root, presented, and
    // childForHomeIndicatorAutoHidden chain.
    bool prefersHomeIndicatorAutoHidden() const;

    // Notifies the host handler that prefersHomeIndicatorAutoHidden may have changed.
    void setNeedsUpdateOfHomeIndicatorAutoHidden();

    // The host's handler for home indicator auto-hidden updates.
    void setHomeIndicatorAutoHiddenHandler(std::function<void()> handler) {
        homeIndicatorAutoHiddenHandler_ = std::move(handler);
    }

    // Makes the performers of the feedback generators whose views are in this scene. Hosts set it from
    // the platform; until they do, those generators play through the application's provider.
    const FeedbackPerformerProvider &feedbackPerformerProvider() const {
        return feedbackPerformerProvider_;
    }

    void setFeedbackPerformerProvider(FeedbackPerformerProvider provider) {
        feedbackPerformerProvider_ = std::move(provider);
    }

    // Has a screen reader say something that the focus does not lead to, such as that a download has ended.
    void postAccessibilityAnnouncement(const std::string &announcement) const {
        if (accessibilityAnnouncementHandler_) {
            accessibilityAnnouncementHandler_(announcement);
        }
    }

    // Set by hosts that can.
    void setAccessibilityAnnouncementHandler(std::function<void(const std::string &)> handler) {
        accessibilityAnnouncementHandler_ = std::move(handler);
    }

    // Host touch input: one digitizer frame in scene coordinates. A contact that begins goes to the
    // window it hits and stays with it; each window that has or receives a touch gets the frame of its
    // own contacts, so a contact missing from the frame ends in the window that holds it.
    virtual void sendEvent(const TouchesFrame &frame);

    // A Tab or an arrow that no responder handles moves the focus (FocusSystem), and the menu key opens the
    // context menu of what has it.
    //
    // On a television the return key, which is the remote's middle button, is a touch in the middle of what
    // has the focus for as long as it is down, and the escape key goes back.
    bool dispatchKey(KeyEvent event);

    // Host input of the button that goes back, such as a phone's or a remote's: closes what is in front, or
    // goes to the previous page, or on a television to the tabs. Returns false if there is nothing to leave.
    bool goBack();

    // The key window's first responder when it takes text: the host keeps the system's text input on for it.
    std::shared_ptr<TextInput> textInput() const;

    // Whether a pointer at a scene location is over a view that takes text, where the system's pointer is
    // a text beam.
    bool hasTextInputAt(lightmorph::Point location);

    // Whether a pointer that presses at a scene location drags what scrolls there, where the system's pointer
    // is a hand.
    bool hasPointerDragScrollingAt(lightmorph::Point location);

    // For hosts whose mouse acts as a finger: whether at a scene location it is a pointer instead, which
    // selects text, drags what has a DragInteraction without waiting and takes a slider to where it presses.
    bool prefersPointerAt(lightmorph::Point location);

    // Host scroll input in scene coordinates: the window under the location when a sequence begins receives
    // the sequence's frames.
    void dispatchScroll(ScrollFrame frame);

    // Routes the hover of a mouse or trackpad, in scene coordinates, to the window under it. Leaving a window
    // ends its hover, and so does a change of who draws the pointer (setDrawsPointer): pointer interactions
    // restyle a drawn pointer only, other hover recognizers follow the platform's cursor too.
    void dispatchHover(HoverFrame frame);

    // What is under a pointer that rests may be another view now, which it hovers from the next update on.
    void contentDidScroll();

    // Host input of what the user drags over the scene from another application, in scene coordinates. Hosts
    // that learn of the items with the drop leave them out. Returns what would happen if the user let go.
    DropOperation dispatchDrag(lightmorph::Point location, std::vector<DragItem> items = {});

    // Returns false if nothing took them.
    bool dispatchDrop(lightmorph::Point location, std::vector<DragItem> items);

    // The drag left the scene, or ended elsewhere.
    void cancelDrag();

    // The scene's pointer lock state: each window's hover event learns of the change and cancels
    // its hover recognizers.
    void setPointerLocked(bool locked);

    // Whether the host reported the pointer locked (setPointerLocked).
    bool isPointerLocked() const {
        return pointerLocked_;
    }

    // Whether the scene's content requests pointer lock: the host locks the pointer when
    // supported by the platform host (for example, via a native host controller or browser
    // requestPointerLock) and reports the result with setPointerLocked. A request without a
    // handler does nothing.
    void setPrefersPointerLocked(bool prefers);

    bool prefersPointerLocked() const {
        return prefersPointerLocked_;
    }

    // The host's handler for pointer lock requests.
    void setPointerLockRequestHandler(std::function<void(bool)> handler) {
        pointerLockRequestHandler_ = std::move(handler);
    }

    // Morphglass design: whether Morphglass draws the pointer itself. A host that hides the platform's cursor
    // over its surface turns it on; each window's pointer arbiter then shows the drawn pointer
    // (detail::DrawnPointerView) at the hover location, above the window's content. Off by default.
    void setDrawsPointer(bool draws);

    bool drawsPointer() const {
        return drawsPointer_;
    }

    // Morphglass design: whether the scene's content asks for the drawn pointer. The host decides, as it does
    // for a pointer lock request: it hides the platform's cursor and calls setDrawsPointer(true) only while
    // this is set and its pointer can hover (the browser host follows the pointer type), and calls
    // setDrawsPointer(false) when it is cleared. Off by default, so the platform's cursor shows.
    void setPrefersDrawnPointer(bool prefers);

    bool prefersDrawnPointer() const {
        return prefersDrawnPointer_;
    }

    // The host's handler for drawn pointer requests (setPrefersDrawnPointer).
    void setDrawnPointerRequestHandler(std::function<void(bool)> handler) {
        drawnPointerRequestHandler_ = std::move(handler);
    }

    // Host transform input in scene coordinates: the window under the location when a sequence begins
    // receives the sequence's frames.
    void dispatchTransform(TransformFrame frame);

    void cancelAllPointers();

    // The host supplies monotonic seconds from its native display callback.
    void update(const UpdateInfo &info);

    void update(double timestamp = 0);

    std::shared_ptr<UpdateLink> createUpdateLink(UpdateLink::Callback callback);

    bool hasPendingGestures() const;

    bool hasPendingUpdates() const;

    // When only timers wait for the scene's updates, the media time the first one fires: a host that can
    // sleep until then needs no updates before.
    std::optional<double> pendingTimerDate() const;

    // Whether something moves with every update, which a host that sleeps between timers waits for.
    bool hasPendingUpdatesBesidesTimers() const;

    private:
    std::vector<std::weak_ptr<UpdateLink>> updateLinks_;
    bool updating_ = false;

    friend class Window;
    friend class Responder;
    friend class Application;
    // The first responder may have others now (Responder::inputView).
    void updateInputViews(bool animated = true);
    void updateSafeArea();
    void layoutForKeyboard(bool animated);
    void orderWindows();

    std::shared_ptr<Window> windowAt(lightmorph::Point location);
    bool openContextMenu(const std::shared_ptr<Window> &window);

    // A pointer that the keyboard or a remote stands for.
    void
    sendPointer(lightmorph::Point location, PointerKind kind, EventButtonMask buttons, PointerPhase phase);

    bool leavePage();

    std::shared_ptr<lightmorph::Layer> layer_;
    TraitCollection traitCollection_;
    EdgeInsets safeAreaInsets_;
    // Without the keyboard.
    EdgeInsets surfaceInsets_;
    double keyboardHeight_ = 0;
    std::shared_ptr<detail::InputWindow> inputWindow_;
    int maximumFramesPerSecond_ = 60;
    std::function<double()> mediaTimeSource_;
    double displayCornerRadius_ = 0;
    lightmorph::Rect displayFrame_;
    std::function<void()> statusBarAppearanceHandler_;
    std::function<void()> homeIndicatorAutoHiddenHandler_;
    std::function<void(bool)> pointerLockRequestHandler_;
    bool pointerLocked_ = false;
    bool prefersPointerLocked_ = false;
    bool drawsPointer_ = false;
    std::function<void(bool)> drawnPointerRequestHandler_;
    bool prefersDrawnPointer_ = false;
    FeedbackPerformerProvider feedbackPerformerProvider_;
    std::function<void(const std::string &)> accessibilityAnnouncementHandler_;
    std::vector<std::shared_ptr<Window>> windows_;
    std::weak_ptr<Window> keyWindow_;
    HoverFrame lastHoverFrame_;
    // Where the button of a remote that is down presses.
    std::optional<lightmorph::Point> remotePress_;
    std::weak_ptr<Window> hoveredWindow_;
    bool contentScrolled_ = false;
    std::weak_ptr<Window> scrollWindow_;
    std::weak_ptr<Window> transformWindow_;
    std::weak_ptr<Application> application_;
    std::unordered_map<uint64_t, std::weak_ptr<Window>> captures_;
    // A drag from another application.
    std::shared_ptr<detail::DropTracker> drop_;
};
} // namespace morphglass
