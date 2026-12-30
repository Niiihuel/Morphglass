//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Media/MediaPlayer/MediaPlayer.h"
#include "Morphglass/Views/View/View.h"
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace morphglass {
class HoverGestureRecognizer;
class ImageView;
class Label;
class PlayerViewController;
class RoutePickerController;
class TapGestureRecognizer;

namespace detail::player {
class PlayerControls;
} // namespace detail::player

// The desktop's: a panel over the video that can be dragged, bars at its edges, or only a button. Elsewhere
// they are the same buttons over the video, whatever the style.
enum class PlayerControlsStyle { Automatic, Inline, Floating, Minimal, None };

// Shows a video and its controls, which come with a tap or with the pointer, and leave by themselves while it
// plays. In a page it can fill the screen, out of its place and back into it.
class PlayerView final : public View {
    public:
    static std::shared_ptr<PlayerView> create(std::shared_ptr<MediaPlayer> player = nullptr);

    ~PlayerView() override;

    const std::shared_ptr<MediaPlayer> &player() const {
        return player_;
    }

    void setPlayer(std::shared_ptr<MediaPlayer> player);

    PlayerControlsStyle controlsStyle() const {
        return style_;
    }

    void setControlsStyle(PlayerControlsStyle style);

    // Whether the video covers the view, and loses what does not fit, instead of fitting in it.
    bool fillsBounds() const {
        return fills_;
    }

    void setFillsBounds(bool fills, bool animated = true);

    bool allowsFullScreen() const {
        return allowsFullScreen_;
    }

    void setAllowsFullScreen(bool allows);

    // The speeds of its menu; without any there is no button for them.
    const std::vector<double> &speeds() const {
        return speeds_;
    }

    void setSpeeds(std::vector<double> speeds);

    // Where the sound can go. Without it there is no button for it.
    const std::shared_ptr<RoutePickerController> &routePicker() const {
        return routePicker_;
    }

    void setRoutePicker(std::shared_ptr<RoutePickerController> picker);

    // What the button for a picture in a picture does, which is the platform's or the app's. Without it there
    // is no button.
    const std::function<void()> &pictureInPictureHandler() const {
        return pictureInPicture_;
    }

    void setPictureInPictureHandler(std::function<void()> handler);

    // Over the video and under the controls.
    const std::shared_ptr<View> &contentOverlayView() const {
        return overlay_;
    }

    bool showsControls() const {
        return showsControls_;
    }

    // While it plays they leave on their own.
    void setShowsControls(bool shows, bool animated = true);

    // Told in the animation with which they come and leave, for what an app has with them, such as a title.
    void setControlsVisibilityHandler(std::function<void(bool visible)> handler) {
        controlsVisibilityHandler_ = std::move(handler);
    }

    bool isFullScreen() const;

    // The player that fills the screen is another one, over everything, with this one's player.
    void setFullScreen(bool fullScreen, bool animated = true);

    void setFullScreenHandler(std::function<void(bool fullScreen)> handler) {
        fullScreenHandler_ = std::move(handler);
    }

    // Plays or pauses with Space, skips with the arrows at the sides and changes the volume with the others.
    // F fills the screen, M mutes and Escape leaves the full screen.
    bool handleKeyEvent(const KeyEvent &event) override;

    bool canBecomeFirstResponder() const override {
        return player_ != nullptr;
    }

    bool canBecomeFocused() const override {
        return player_ != nullptr;
    }

    std::optional<FocusEffect> focusEffect() const override;

    void togglePlaying();

    void skip(double seconds);

    protected:
    void layoutSubviews() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    void safeAreaInsetsDidChange() override;

    void didMoveToWindow() override;

    bool advanceAnimations(double timestamp) override;

    private:
    friend class PlayerViewController;
    friend class detail::player::PlayerControls;

    PlayerView() = default;

    void install();

    void rebuildControls();

    // What the player says, without the time.
    void playerDidChange();

    void updateFrame();

    void updateSubtitle();

    bool isDesktop() const;

    // Anything the user does with the controls keeps them.
    void keepControls();

    void applyControlsVisibility(bool animated);

    void tapped(TapGestureRecognizer &gesture);

    void doubleTapped(TapGestureRecognizer &gesture);

    void hovered(HoverGestureRecognizer &gesture);

    lightmorph::Rect pictureFrame() const;

    std::shared_ptr<MediaPlayer> player_;
    // The black behind the video, which takes the taps.
    std::shared_ptr<View> surface_;
    std::shared_ptr<ImageView> video_;
    std::shared_ptr<View> overlay_;
    std::shared_ptr<View> dimming_;
    std::shared_ptr<Label> subtitle_;
    std::shared_ptr<detail::player::PlayerControls> controls_;
    // The subtitles and the sounds that the controls have menus for.
    std::pair<std::vector<std::string>, std::vector<std::string>> languages_;
    std::shared_ptr<RoutePickerController> routePicker_;
    std::function<void()> pictureInPicture_;
    std::function<void(bool)> fullScreenHandler_;
    std::function<void(bool)> controlsVisibilityHandler_;
    std::vector<double> speeds_{0.5, 1, 1.25, 1.5, 2};
    // The full screen's controller: of the one in the page, the one it opened; of the other, its own.
    std::weak_ptr<PlayerViewController> fullScreen_;
    bool fillsScreen_ = false;
    PlayerControlsStyle style_ = PlayerControlsStyle::Automatic;
    bool fills_ = false;
    bool allowsFullScreen_ = true;
    bool showsControls_ = true;
    bool wasPlaying_ = false;
    // When the controls leave, if nothing keeps them: some time after the next frame, when it is not set.
    std::optional<double> hidesAt_;
    std::weak_ptr<Window> commandWindow_;
    bool desktop_ = false;
};
} // namespace morphglass
