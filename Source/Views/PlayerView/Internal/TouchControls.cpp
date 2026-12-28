//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/PlayerView/Internal/PlayerControls.h"
#include "Morphglass/Animation/Animation.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Text/Localization/Localization.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace morphglass::detail::player {
namespace {
// Measured from AVPlayerViewController in iOS 27, on a phone and on a tablet.
struct Metrics {
    double buttonHeight;
    double playSide;
    double skipSide;
    double playSymbol;
    double skipSymbol;
    double timeFont;
    double timeInset;
    double timeSpacing;
    // From the bar to the edge of the video.
    double top;
    double bottom;
    double side;
};

constexpr Metrics inPage{38, 72, 52, 31.5, 22.5, 12, 11, 6, 8.5, 5, 8};
constexpr Metrics onScreen{44, 92, 64, 38, 28, 13, 16, 12, 24, 24, 21};

// The widths that the symbols of a capsule take in it, and what is around and between them.
constexpr double fullScreenWidth = 19;
constexpr double pictureInPictureWidth = 24.5;
constexpr double routeWidth = 30;
constexpr double speedWidth = 23.3;
constexpr double languagesWidth = 26.3;
constexpr double moreWidth = 21;
constexpr double symbolInset = 11;
constexpr double topSpacing = 26;
constexpr double menuSpacing = 30;
constexpr double glassSpacing = 12;
// The menu's button in the bar is nearer to the time than the texts are to the bar's end.
constexpr double barMenuSpacing = 8;
constexpr double timelineHeight = 34;
// The volume in a page, and each menu with its own button, need the width of a phone on its side.
constexpr double wideWidth = 600;

class TouchControls final : public PlayerControls {
    public:
    using PlayerControls::PlayerControls;

    void install() override {
        const auto view = owner();
        const auto &metrics = this->metrics();
        container_ = std::make_shared<VisualEffectView>(GlassContainerEffect::effectWithSpacing());
        addSubview(container_);

        if (fillsScreen()) {
            addTop(
                makeButton("xmark", 19, [](PlayerView &view) { view.setFullScreen(false); }), fullScreenWidth
            );
        } else if (view->allowsFullScreen()) {
            addTop(makeFullScreenButton(16.5), fullScreenWidth);
        }
        if (view->pictureInPictureHandler()) {
            addTop(
                makeButton("pip.enter", 16, [](PlayerView &view) { view.pictureInPictureHandler()(); }),
                pictureInPictureWidth
            );
        }
        if (view->routePicker()) {
            addTop(makeRouteButton(18), routeWidth);
        }

        backward_ = addCircle(makeSkipButton(false, 10, metrics.skipSymbol, ImageSymbolWeight::Semibold));
        playButton_ =
            makeButton("play.fill", metrics.playSymbol, [](PlayerView &view) { view.togglePlaying(); });
        play_ = addCircle(playButton_);
        forward_ = addCircle(makeSkipButton(true, 10, metrics.skipSymbol, ImageSymbolWeight::Semibold));

        muteButton_ = makeButton("speaker.wave.3.fill", 13.5, [](PlayerView &view) {
            view.player()->setMuted(!view.player()->isMuted());
        });
        mute_ = addCircle(muteButton_);

        bar_ = makeGlass();
        container_->contentView()->addSubview(bar_);
        elapsed_ = makeTimeLabel(metrics.timeFont);
        remaining_ = makeTimeLabel(metrics.timeFont);
        remaining_->setTextAlignment(TextAlignment::Right);
        timeline_ = makeTimeline(SliderStyle::Thumbless);
        for (const std::shared_ptr<View> &part :
             {std::shared_ptr<View>(elapsed_),
              std::shared_ptr<View>(remaining_),
              std::shared_ptr<View>(timeline_)}) {
            bar_->contentView()->addSubview(part);
        }
    }

    void update() override {
        PlayerControls::update();
        setHoldsTimeline(timeline_->isTracking());
    }

    bool dims() const override {
        return !holdsTimeline_;
    }

    protected:
    void layoutSubviews() override {
        const auto size = bounds().size;
        const auto &metrics = this->metrics();
        const auto safe = fillsScreen() ? safeAreaInsets() : EdgeInsets{};
        const double left = std::max(safe.left, metrics.side);
        const double right = size.width - std::max(safe.right, metrics.side);
        const double top = std::max(safe.top, metrics.top);
        const double bottom = size.height - std::max(safe.bottom, metrics.bottom);
        container_->setFrame({0, 0, size.width, size.height});
        layoutTop(left, top);
        place(mute_, {right - metrics.buttonHeight, top, metrics.buttonHeight, metrics.buttonHeight});
        if (away_.empty()) {
            mute_->setHidden(!fillsScreen() && size.width < wideWidth);
        }
        layoutTransport(right - left);
        rebuildMenus(!fillsScreen() || size.width < wideWidth);
        layoutBar({left, bottom - metrics.buttonHeight, std::max(0.0, right - left), metrics.buttonHeight});
    }

    private:
    struct Item {
        std::shared_ptr<SymbolButton> button;
        double width;
    };

    const Metrics &metrics() const {
        return fillsScreen() ? onScreen : inPage;
    }

    // While a finger is on the time there is only its bar over the video as it is.
    void setHoldsTimeline(bool holds) {
        if (holdsTimeline_ == holds) {
            return;
        }
        holdsTimeline_ = holds;
        const auto animation = Animation::easeInOut(holds ? 0.25 : 0.15);
        if (holds) {
            for (const auto &view : container_->contentView()->subviews()) {
                if (view != bar_ && !view->isHidden()) {
                    away_.push_back(std::static_pointer_cast<VisualEffectView>(view));
                }
            }
        }
        for (const auto &glass : holds ? away_ : std::exchange(away_, {})) {
            glass->setGlassHidden(holds, GlassEffectTransition::Materialize, animation);
        }
        updateDimming();
        stay();
    }

    static void place(const std::shared_ptr<VisualEffectView> &glass, lightmorph::Rect frame) {
        glass->setFrame(frame);
        glass->setContinuousCornerRadius(std::min(frame.size.width, frame.size.height) / 2);
        // A circle's button is all of it.
        if (const auto content = glass->contentView()->subviews(); content.size() == 1) {
            content[0]->setFrame({0, 0, frame.size.width, frame.size.height});
        }
    }

    std::shared_ptr<VisualEffectView> addCircle(const std::shared_ptr<View> &button) {
        const auto glass = makeGlass();
        glass->contentView()->addSubview(button);
        container_->contentView()->addSubview(glass);
        return glass;
    }

    // In a page they share a capsule, and over the whole screen each has its own circle.
    void addTop(std::shared_ptr<SymbolButton> button, double width) {
        if (fillsScreen() || top_.empty()) {
            topGlass_.push_back(addCircle(button));
        } else {
            topGlass_[0]->contentView()->addSubview(button);
        }
        top_.push_back({std::move(button), width});
    }

    // The width of a capsule with the items side by side, after placing them in it.
    static double layoutItems(const std::vector<Item> &items, double spacing, double height) {
        double x = symbolInset;
        for (const auto &item : items) {
            item.button->setFrame({x - spacing / 2, 0, item.width + spacing, height});
            x += item.width + spacing;
        }
        return x - spacing + symbolInset;
    }

    void layoutTop(double x, double y) {
        const double height = metrics().buttonHeight;
        if (top_.empty()) {
            return;
        }
        if (fillsScreen() || top_.size() == 1) {
            for (const auto &glass : topGlass_) {
                place(glass, {x, y, height, height});
                x += height + glassSpacing;
            }
            return;
        }
        place(topGlass_[0], {x, y, layoutItems(top_, topSpacing, height), height});
    }

    void layoutTransport(double width) {
        const auto &metrics = this->metrics();
        const lightmorph::Point center{bounds().size.width / 2, bounds().size.height / 2};
        const double left = std::max(0.0, width - metrics.playSide - 2 * metrics.skipSide);
        const double spacing = std::min(68.0, 7 + 0.137 * left);
        const auto circle = [&](const std::shared_ptr<VisualEffectView> &glass, double x, double side) {
            place(glass, {x - side / 2, center.y - side / 2, side, side});
        };
        const double offset = (metrics.playSide + metrics.skipSide) / 2 + spacing;
        circle(play_, center.x, metrics.playSide);
        circle(backward_, center.x - offset, metrics.skipSide);
        circle(forward_, center.x + offset, metrics.skipSide);
    }

    // One button for each menu, or one for all where there is no room.
    void rebuildMenus(bool joined) {
        if (joined_ == joined) {
            return;
        }
        joined_ = joined;
        for (const auto &item : menus_) {
            item.button->removeFromSuperview();
        }
        menus_.clear();
        if (menuGlass_) {
            menuGlass_->removeFromSuperview();
            menuGlass_.reset();
        }
        const auto speeds = [this] { return speedMenu(false, Localization::text("Playback Speed")); };
        const auto languages = [this] { return languageMenu(false, true); };
        const bool hasSpeeds = speeds() != nullptr;
        const bool hasLanguages = languages() != nullptr;
        if (joined && hasSpeeds && hasLanguages) {
            const auto all = [this] { return Menu::create({speedMenu(true), languageMenu(true, true)}); };
            menus_.push_back({makeMenuButton("ellipsis", 20, all), moreWidth});
        } else {
            if (hasSpeeds) {
                menus_.push_back({makeMenuButton("gauge.with.needle", 18.5, speeds), speedWidth});
            }
            if (hasLanguages) {
                menus_.push_back({makeMenuButton("captions.bubble", 18.5, languages), languagesWidth});
            }
        }
        if (menus_.empty()) {
            return;
        }
        if (fillsScreen()) {
            menuGlass_ = makeGlass();
            container_->contentView()->addSubview(menuGlass_);
        }
        for (const auto &item : menus_) {
            // The titles stay at the top.
            item.button->setPreferredMenuElementOrder(MenuElementOrder::Fixed);
            (menuGlass_ ? menuGlass_ : bar_)->contentView()->addSubview(item.button);
        }
    }

    void layoutBar(lightmorph::Rect frame) {
        const auto &metrics = this->metrics();
        const double height = frame.size.height;
        bar_->setBounds({0, 0, frame.size.width, frame.size.height});
        bar_->setCenter({frame.origin.x + frame.size.width / 2, frame.origin.y + frame.size.height / 2});
        bar_->setContinuousCornerRadius(height / 2);
        double end = frame.size.width - metrics.timeInset;
        if (menuGlass_) {
            const double width = menus_.size() == 1 ? height : layoutItems(menus_, menuSpacing, height);
            place(
                menuGlass_,
                {frame.origin.x + frame.size.width - width,
                 frame.origin.y - glassSpacing - height,
                 width,
                 height}
            );
        } else if (!menus_.empty()) {
            const double width = menus_[0].width;
            menus_[0].button->setFrame({end - width - barMenuSpacing, 0, width + 2 * barMenuSpacing, height});
            end -= width + barMenuSpacing;
        }
        const auto media = player();
        const double duration = media ? media->duration() : 0;
        const double elapsedWidth =
            isLive() ? 0 : std::max(27.3, widthOfTime(*elapsed_, timeText(duration, duration)));
        const double remainingWidth = isLive() ? widthOfTime(*remaining_, Localization::text("LIVE"))
                                               : widthOfTime(*remaining_, timeText(duration, duration, true));
        const double line = remaining_->font().lineHeight();
        elapsed_->setFrame({metrics.timeInset, (height - line) / 2, elapsedWidth, line});
        remaining_->setFrame({end - remainingWidth, (height - line) / 2, remainingWidth, line});
        const double start = metrics.timeInset + (isLive() ? 0 : elapsedWidth + metrics.timeSpacing);
        timeline_->setFrame(
            {start,
             (height - timelineHeight) / 2,
             std::max(0.0, end - remainingWidth - metrics.timeSpacing - start),
             timelineHeight}
        );
    }

    std::shared_ptr<VisualEffectView> container_;
    std::vector<Item> top_;
    std::vector<std::shared_ptr<VisualEffectView>> topGlass_;
    std::shared_ptr<VisualEffectView> backward_;
    std::shared_ptr<VisualEffectView> play_;
    std::shared_ptr<VisualEffectView> forward_;
    std::shared_ptr<VisualEffectView> mute_;
    std::shared_ptr<VisualEffectView> menuGlass_;
    std::shared_ptr<VisualEffectView> bar_;
    std::vector<Item> menus_;
    std::optional<bool> joined_;
    bool holdsTimeline_ = false;
    // What is hidden meanwhile.
    std::vector<std::shared_ptr<VisualEffectView>> away_;
};
} // namespace

std::shared_ptr<PlayerControls> makeTouchControls(const std::shared_ptr<PlayerView> &owner) {
    return std::make_shared<TouchControls>(owner);
}
} // namespace morphglass::detail::player
