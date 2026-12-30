//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/PlayerView/PlayerView.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Controllers/PlayerViewController/PlayerViewController.h"
#include "Morphglass/Controllers/RoutePickerController/RoutePickerController.h"
#include "Morphglass/Controllers/Transition/ZoomTransition.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Source/Application/Internal/TelevisionMeasures.h"
#include "Source/Views/PlayerView/Internal/PlayerControls.h"
#include <algorithm>
#include <cmath>

namespace morphglass {
namespace {
// Measured from AVKit in iOS 27 and macOS 27.
constexpr float dimmed = 0.4f;
constexpr double fadeDuration = 0.15;
constexpr double restBeforeHiding = 3;
constexpr double volumeStep = 1.0 / 16;
constexpr double televisionControlsScale = 2;
// Of the subtitles, by the height of the picture.
constexpr double subtitleSize = 0.055;
constexpr double subtitleBottom = 0.06;
// What the controls take at the bottom of a video.
constexpr double barInPage = 50;
constexpr double barOnScreen = 128;
} // namespace

std::shared_ptr<PlayerView> PlayerView::create(std::shared_ptr<MediaPlayer> player) {
    const auto view = std::shared_ptr<PlayerView>(new PlayerView());
    view->install();
    view->setPlayer(std::move(player));
    return view;
}

PlayerView::~PlayerView() = default;

void PlayerView::install() {
    // The controls are over a video, whatever the appearance of the app is.
    setOverrideUserInterfaceStyle(UserInterfaceStyle::Dark);
    surface_ = std::make_shared<View>();
    surface_->setBackgroundColor(Color::black());
    surface_->setClipsToBounds(true);
    video_ = std::make_shared<ImageView>();
    video_->setContentGravity(lightmorph::ContentGravity::Resize);
    overlay_ = std::make_shared<View>();
    dimming_ = std::make_shared<View>();
    dimming_->setBackgroundColor(Color::black().withAlphaComponent(dimmed));
    dimming_->setUserInteractionEnabled(false);
    dimming_->setAlpha(0);
    subtitle_ = std::make_shared<Label>();
    subtitle_->setUserInteractionEnabled(false);
    subtitle_->setTextAlignment(TextAlignment::Center);
    subtitle_->setNumberOfLines(0);
    subtitle_->setTextColor(Color::white());
    subtitle_->setBackgroundColor(Color::black().withAlphaComponent(0.6f));
    subtitle_->layer()->setCornerRadius(4);
    subtitle_->setHidden(true);
    addSubview(surface_);
    surface_->addSubview(video_);
    surface_->addSubview(overlay_);
    addSubview(dimming_);
    addSubview(subtitle_);

    const auto self = std::static_pointer_cast<PlayerView>(shared_from_this());
    const auto tap = std::make_shared<TapGestureRecognizer>();
    tap->addTarget(self, &PlayerView::tapped);
    surface_->addGestureRecognizer(tap);
    const auto doubleTap = std::make_shared<TapGestureRecognizer>(2);
    doubleTap->addTarget(self, &PlayerView::doubleTapped);
    surface_->addGestureRecognizer(doubleTap);
    const auto hover = std::make_shared<HoverGestureRecognizer>();
    hover->addTarget(self, &PlayerView::hovered);
    addGestureRecognizer(hover);
}

void PlayerView::setPlayer(std::shared_ptr<MediaPlayer> player) {
    if (player_ == player && controls_) {
        return;
    }
    player_ = std::move(player);
    if (player_) {
        const auto self = std::static_pointer_cast<PlayerView>(shared_from_this());
        const std::weak_ptr<PlayerView> weak = self;
        player_->addObserver(self, [weak, media = player_.get()] {
            if (const auto view = weak.lock(); view && view->player_.get() == media) {
                view->playerDidChange();
            }
        });
    }
    updateFrame();
    updateSubtitle();
    rebuildControls();
}

bool PlayerView::isDesktop() const {
    return traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Mac;
}

void PlayerView::rebuildControls() {
    if (controls_) {
        controls_->removeFromSuperview();
        controls_.reset();
    }
    desktop_ = isDesktop();
    if (player_ && style_ != PlayerControlsStyle::None) {
        const auto self = std::static_pointer_cast<PlayerView>(shared_from_this());
        const auto style = style_ != PlayerControlsStyle::Automatic ? style_
                           : fillsScreen_                           ? PlayerControlsStyle::Floating
                                                                    : PlayerControlsStyle::Inline;
        controls_ = desktop_ ? detail::player::makeDesktopControls(self, style)
                             : detail::player::makeTouchControls(self);
        languages_ = {player_->subtitles(), player_->audioTracks()};
        controls_->install();
        addSubview(controls_);
        controls_->update();
    }
    View::performWithoutAnimation([&] { applyControlsVisibility(false); });
    setNeedsLayout();
}

void PlayerView::playerDidChange() {
    updateFrame();
    updateSubtitle();
    // Those of a file are known once it is open.
    if (controls_ && !controls_->isBusy() &&
        languages_ != std::pair(player_->subtitles(), player_->audioTracks())) {
        rebuildControls();
    } else if (controls_) {
        controls_->update();
    }
    // What stops keeps its controls, and what begins has them for a while.
    if (player_->isPlaying()) {
        keepControls();
    }
    setNeedsAnimationUpdate();
}

void PlayerView::setControlsStyle(PlayerControlsStyle style) {
    if (style_ != style) {
        style_ = style;
        rebuildControls();
    }
}

void PlayerView::setFillsBounds(bool fills, bool animated) {
    if (fills_ == fills) {
        return;
    }
    fills_ = fills;
    const auto place = [this] { video_->setFrame(pictureFrame()); };
    if (animated && window()) {
        Animation::smooth(0.35).perform(place);
    } else {
        place();
    }
}

void PlayerView::setAllowsFullScreen(bool allows) {
    if (allowsFullScreen_ != allows) {
        allowsFullScreen_ = allows;
        rebuildControls();
    }
}

void PlayerView::setSpeeds(std::vector<double> speeds) {
    if (speeds_ != speeds) {
        speeds_ = std::move(speeds);
        rebuildControls();
    }
}

void PlayerView::setRoutePicker(std::shared_ptr<RoutePickerController> picker) {
    if (routePicker_ != picker) {
        routePicker_ = std::move(picker);
        rebuildControls();
    }
}

void PlayerView::setPictureInPictureHandler(std::function<void()> handler) {
    pictureInPicture_ = std::move(handler);
    rebuildControls();
}

void PlayerView::setShowsControls(bool shows, bool animated) {
    // A reader cannot bring back what it does not see.
    shows = shows || traitCollection().accessibilityVoiceOverEnabled;
    hidesAt_.reset();
    setNeedsAnimationUpdate();
    if (showsControls_ != shows) {
        showsControls_ = shows;
        applyControlsVisibility(animated && window());
    }
}

void PlayerView::applyControlsVisibility(bool animated) {
    const auto apply = [this] {
        if (controls_) {
            controls_->setAlpha(showsControls_ ? 1 : 0);
        }
        dimming_->setAlpha(showsControls_ && controls_ && controls_->dims() ? 1 : 0);
        if (controlsVisibilityHandler_) {
            controlsVisibilityHandler_(showsControls_);
        }
        setNeedsLayout();
        layoutIfNeeded();
    };
    if (controls_) {
        controls_->setUserInteractionEnabled(showsControls_);
    }
    if (animated) {
        Animation::easeInOut(fadeDuration).perform(apply);
    } else {
        apply();
    }
}

void PlayerView::keepControls() {
    hidesAt_.reset();
    setNeedsAnimationUpdate();
}

void PlayerView::togglePlaying() {
    if (!player_) {
        return;
    }
    if (player_->isPlaying()) {
        player_->pause();
        return;
    }
    // From the start again.
    if (std::isfinite(player_->duration()) && player_->duration() > 0 &&
        player_->currentTime() >= player_->duration()) {
        player_->seek(0);
    }
    player_->play();
}

void PlayerView::skip(double seconds) {
    if (player_ && std::isfinite(player_->duration())) {
        player_->seek(std::clamp(player_->currentTime() + seconds, 0.0, player_->duration()));
        keepControls();
    }
}

bool PlayerView::isFullScreen() const {
    const auto controller = fullScreen_.lock();
    return fillsScreen_ || (controller && controller->presentingViewController());
}

void PlayerView::setFullScreen(bool fullScreen, bool animated) {
    if (fullScreen == isFullScreen()) {
        return;
    }
    if (!fullScreen) {
        fullScreen_.lock()->dismiss(animated);
        return;
    }
    const auto presenter = viewControllerForAncestor();
    if (!presenter || !player_) {
        return;
    }
    const auto controller = PlayerViewController::create(player_);
    const auto &screen = controller->playerView();
    screen->speeds_ = speeds_;
    screen->routePicker_ = routePicker_;
    screen->pictureInPicture_ = pictureInPicture_;
    screen->style_ = style_;
    screen->rebuildControls();
    const std::weak_ptr<PlayerView> weak = std::static_pointer_cast<PlayerView>(shared_from_this());
    controller->setPreferredTransition(
        ZoomTransition{
            .sourceView = [weak](ViewController &) -> std::shared_ptr<View> { return weak.lock(); },
            // The two pictures are seen as one, wherever the edges of the screen and of the page are.
            .alignmentRect =
                [weak, screen = std::weak_ptr(screen)](ViewController &) -> std::optional<lightmorph::Rect> {
                const auto small = weak.lock();
                const auto large = screen.lock();
                if (!small || !large) {
                    return std::nullopt;
                }
                const auto from = small->pictureFrame();
                const auto to = large->pictureFrame();
                const auto size = small->bounds().size;
                const double scale = from.size.width > 0 ? to.size.width / from.size.width : 0;
                return lightmorph::Rect{
                    to.origin.x - from.origin.x * scale,
                    to.origin.y - from.origin.y * scale,
                    size.width * scale,
                    size.height * scale
                };
            },
            .dimmingColor = Color::black(),
            .interactiveDismissShouldBegin =
                [screen = std::weak_ptr(screen)](lightmorph::Point) {
                    const auto view = screen.lock();
                    return view && !(view->controls_ && view->controls_->isBusy());
                },
        }
    );
    controller->closed_ = [weak] {
        if (const auto view = weak.lock()) {
            view->fullScreen_.reset();
            view->setShowsControls(!view->desktop_);
            if (view->fullScreenHandler_) {
                view->fullScreenHandler_(false);
            }
        }
    };
    fullScreen_ = controller;
    setShowsControls(false, animated);
    presenter->present(controller, animated);
    if (fullScreenHandler_) {
        fullScreenHandler_(true);
    }
}

bool PlayerView::handleKeyEvent(const KeyEvent &event) {
    if (!event.pressed || !player_ || event.modifiers != 0) {
        return View::handleKeyEvent(event);
    }
    const double jump = desktop_ ? 15 : 10;
    const auto changeVolume = [this](double by) {
        player_->setMuted(false);
        player_->setVolume(std::clamp(player_->volume() + by, 0.0, 1.0));
    };
    if ((event.key == Key::Up || event.key == Key::Down) && detail::isTelevision(traitCollection())) {
        // The volume is the television's, and a remote goes to its controls and out of it.
        return View::handleKeyEvent(event);
    }
    switch (event.key) {
        case Key::Space:
        case Key::PlayPause:
            togglePlaying();
            break;
        case Key::Left:
            skip(-jump);
            break;
        case Key::Right:
            skip(jump);
            break;
        case Key::Up:
            changeVolume(volumeStep);
            break;
        case Key::Down:
            changeVolume(-volumeStep);
            break;
        case Key::Escape:
            if (!isFullScreen()) {
                return View::handleKeyEvent(event);
            }
            setFullScreen(false);
            break;
        default:
            if (event.characters == "f" && (allowsFullScreen_ || fillsScreen_)) {
                setFullScreen(!isFullScreen());
            } else if (event.characters == "m") {
                player_->setMuted(!player_->isMuted());
            } else {
                return View::handleKeyEvent(event);
            }
            break;
    }
    setShowsControls(true);
    return true;
}

void PlayerView::tapped(TapGestureRecognizer &gesture) {
    if (gesture.state() == GestureState::Ended && player_) {
        if (detail::isTelevision(traitCollection())) {
            // The middle of a remote plays and pauses.
            togglePlaying();
            setShowsControls(true);
            return;
        }
        becomeFirstResponder();
        // With a pointer they are there while it is.
        setShowsControls(desktop_ || !showsControls_);
    }
}

void PlayerView::doubleTapped(TapGestureRecognizer &gesture) {
    if (gesture.state() != GestureState::Ended) {
        return;
    }
    if (desktop_) {
        if (allowsFullScreen_ || fillsScreen_) {
            setFullScreen(!isFullScreen());
        }
    } else if (fillsScreen_) {
        setFillsBounds(!fills_);
    }
}

void PlayerView::hovered(HoverGestureRecognizer &gesture) {
    if (!desktop_) {
        return;
    }
    const bool leaves = gesture.state() == GestureState::Ended || gesture.state() == GestureState::Cancelled;
    if (!leaves) {
        setShowsControls(true);
    } else if (!(controls_ && controls_->isBusy())) {
        setShowsControls(false);
    }
}

// The place nearest to `side` that is whole in points and in pixels, or the end of the view:
// between two pixels a side is blurred, and a display cannot show such a picture by itself.
static double wholeSide(double side, double end, double pixelsPerPoint) {
    int step = 1;
    while (step < 6 && std::abs(step * pixelsPerPoint - std::round(step * pixelsPerPoint)) > 1e-3) {
        ++step;
    }
    // With other scales, such as 2.625, it would be too far, and pixels are what is seen.
    const double whole =
        step < 6 ? std::round(side / step) * step : std::round(side * pixelsPerPoint) / pixelsPerPoint;
    return whole > end || end - side < std::abs(whole - side) ? end : whole;
}

lightmorph::Rect PlayerView::pictureFrame() const {
    const auto area = bounds().size;
    const auto image = video_->image();
    const auto size = image ? image->size() : lightmorph::Size{};
    if (size.width <= 0 || size.height <= 0) {
        return {0, 0, area.width, area.height};
    }
    const double across = area.width / size.width;
    const double down = area.height / size.height;
    const double scale = fills_ ? std::max(across, down) : std::min(across, down);
    const lightmorph::Size shown{size.width * scale, size.height * scale};
    const lightmorph::Point origin{(area.width - shown.width) / 2, (area.height - shown.height) / 2};
    if (fills_) {
        return {origin.x, origin.y, shown.width, shown.height};
    }
    const double pixels = traitCollection().displayScale;
    const double left = wholeSide(origin.x, area.width, pixels);
    const double top = wholeSide(origin.y, area.height, pixels);
    return {
        left,
        top,
        wholeSide(origin.x + shown.width, area.width, pixels) - left,
        wholeSide(origin.y + shown.height, area.height, pixels) - top
    };
}

void PlayerView::updateFrame() {
    // Behind its full screen nobody sees it, and each picture would have the window drawn again.
    const auto screen = fillsScreen_ ? nullptr : fullScreen_.lock();
    if (screen && screen->presentingViewController() && !screen->isTransitioning()) {
        return;
    }
    const auto frame = player_ ? player_->frame() : nullptr;
    if (frame == video_->image()) {
        return;
    }
    const auto before = video_->image() ? video_->image()->size() : lightmorph::Size{};
    video_->setImage(frame);
    if (!frame || frame->size().width != before.width || frame->size().height != before.height) {
        setNeedsLayout();
    }
}

void PlayerView::updateSubtitle() {
    const auto text = player_ ? player_->subtitleText() : std::string{};
    if (text != subtitle_->text()) {
        subtitle_->setText(text);
        subtitle_->setHidden(text.empty());
        setNeedsLayout();
    }
}

void PlayerView::layoutSubviews() {
    const auto size = bounds().size;
    const lightmorph::Rect area{0, 0, size.width, size.height};
    surface_->setFrame(area);
    overlay_->setFrame(area);
    dimming_->setFrame(area);
    if (controls_) {
        // They are seen from farther on a television.
        const double scale = detail::isTelevision(traitCollection()) ? televisionControlsScale : 1;
        controls_->setBounds({0, 0, size.width / scale, size.height / scale});
        controls_->setCenter({size.width / 2, size.height / 2});
        controls_->setTransform(lightmorph::Transform3D::scale(scale, scale, 1));
        auto traits = controls_->traitOverrides();
        traits.displayScale = scale > 1 ? traitCollection().displayScale * scale : 0;
        controls_->setTraitOverrides(traits);
    }
    const auto picture = pictureFrame();
    video_->setFrame(picture);
    if (!subtitle_->isHidden()) {
        const double height = std::min(picture.size.height, size.height);
        const double bottom = std::min(picture.origin.y + picture.size.height, size.height);
        subtitle_->setFont(
            Font::systemFont(
                std::clamp(
                    height * subtitleSize, 12.0, detail::isTelevision(traitCollection()) ? 60.0 : 36.0
                ),
                FontWeight::Medium
            )
        );
        const auto fits = subtitle_->sizeThatFits({size.width * 0.8, height});
        const double free = showsControls_ && controls_
                                ? size.height - (fillsScreen_ ? barOnScreen : barInPage)
                                : size.height;
        const double end = std::min(bottom - height * subtitleBottom, free);
        const double width = fits.width + 12;
        subtitle_->setFrame({(size.width - width) / 2, end - fits.height - 4, width, fits.height + 4});
    }
}

void PlayerView::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    if (traitCollection().accessibilityVoiceOverEnabled && !previous.accessibilityVoiceOverEnabled) {
        setShowsControls(true);
    }
    if (controls_ && desktop_ != isDesktop()) {
        rebuildControls();
    }
}

void PlayerView::safeAreaInsetsDidChange() {
    View::safeAreaInsetsDidChange();
    if (controls_) {
        controls_->setNeedsLayout();
    }
}

void PlayerView::didMoveToWindow() {
    View::didMoveToWindow();
    setNeedsAnimationUpdate();
    const auto window = this->window();
    if (const auto previous = commandWindow_.lock(); previous && previous != window) {
        previous->setKeyCommand(this, std::nullopt);
    }
    commandWindow_ = window;
    if (window) {
        // The key of a remote or a keyboard for it plays it without the focus.
        // shortcut: with several players in a window it is one of them, until the app needs to say which.
        const auto weak = std::weak_ptr(std::static_pointer_cast<PlayerView>(shared_from_this()));
        window->setKeyCommand(this, KeyCommand{.key = Key::PlayPause, .modifiers = 0, .handler = [weak] {
                                                   if (const auto view = weak.lock(); view && view->player_) {
                                                       view->togglePlaying();
                                                       view->setShowsControls(true);
                                                   }
                                               }});
    }
}

std::optional<FocusEffect> PlayerView::focusEffect() const {
    const auto size = bounds().size;
    if (!detail::isTelevision(traitCollection())) {
        return View::focusEffect();
    }
    // What fills the screen has nowhere to come closer to.
    const auto owner = window();
    if (isFullScreen() || (owner && size.width >= owner->bounds().size.width)) {
        return std::nullopt;
    }
    return FocusEffect{
        {0, 0, size.width, size.height}, layer()->cornerRadius(), nullptr, FocusStyle::Picture
    };
}

bool PlayerView::advanceAnimations(double timestamp) {
    const bool pending = View::advanceAnimations(timestamp);
    if (!player_ || !window()) {
        return pending;
    }
    player_->setDisplayTime(timestamp);
    player_->update();
    updateFrame();
    updateSubtitle();
    const bool playing = player_->isPlaying();
    if (std::exchange(wasPlaying_, playing) && !playing && !desktop_ && (fillsScreen_ || !isFullScreen())) {
        setShowsControls(true);
    }
    if (showsControls_ && controls_) {
        controls_->update();
        if (!playing || controls_->isBusy()) {
            hidesAt_.reset();
        } else if (!hidesAt_) {
            hidesAt_ = timestamp + restBeforeHiding;
        } else if (timestamp >= *hidesAt_) {
            setShowsControls(false);
        }
    }
    return pending || playing || player_->isWaiting() || (controls_ && controls_->isBusy());
}
} // namespace morphglass
