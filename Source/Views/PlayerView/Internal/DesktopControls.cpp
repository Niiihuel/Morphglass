//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/PlayerView/Internal/PlayerControls.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Text/Localization/Localization.h"
#include <algorithm>
#include <cmath>

namespace morphglass::detail::player {
namespace {
// Measured from AVPlayerView in macOS 27.
constexpr lightmorph::Size panelSize{457, 100};
constexpr double panelRadius = 24;
constexpr double panelInset = 16;
constexpr double panelBottom = 51;
constexpr double panelTopRow = 31;
constexpr double panelTimeRow = 73.5;
constexpr double minimalSide = 64;
constexpr double barHeight = 36;
constexpr double barMargin = 6;
constexpr double timeFont = 12;
constexpr double sliderHeight = 16;
constexpr double timeSpacing = 9;
constexpr double elapsedSpacing = 17;
constexpr double auxiliarySpacing = 18;
constexpr float trackAlpha = 0.12f;
constexpr float quietAlpha = 0.6f;

class DesktopControls final : public PlayerControls {
    public:
    DesktopControls(const std::shared_ptr<PlayerView> &owner, PlayerControlsStyle style)
        : PlayerControls(owner), style_(style) {}

    bool dims() const override {
        return false;
    }

    void install() override {
        glass_ = makeGlass(false);
        addSubview(glass_);
        const auto content = glass_->contentView();
        const bool minimal = style_ == PlayerControlsStyle::Minimal;
        const bool floating = style_ == PlayerControlsStyle::Floating;
        playButton_ =
            makeButton("play.fill", style_ == PlayerControlsStyle::Inline ? 15 : 29, [](PlayerView &view) {
                view.togglePlaying();
            });
        content->addSubview(playButton_);
        if (minimal) {
            return;
        }
        for (const bool forward : {false, true}) {
            auto &button = skips_[forward];
            button = floating ? makeFastButton(forward)
                              : makeSkipButton(forward, 15, 14.5, ImageSymbolWeight::Medium);
            content->addSubview(button);
        }
        elapsed_ = makeTimeLabel(timeFont);
        remaining_ = makeTimeLabel(timeFont);
        remaining_->setTextAlignment(TextAlignment::Right);
        remaining_->setUserInteractionEnabled(true);
        showsRemaining_ = false;
        const auto tap = std::make_shared<TapGestureRecognizer>();
        const auto self = std::static_pointer_cast<DesktopControls>(shared_from_this());
        tap->addTarget(self, &DesktopControls::changeTime);
        remaining_->addGestureRecognizer(tap);
        timeline_ = makeTimeline(SliderStyle::Default);
        timeline_->setMaximumTrackTintColor(Color::white().withAlphaComponent(trackAlpha));
        volume_ = makeVolumeSlider(SliderStyle::Default);
        muteButton_ = makeButton("speaker.wave.3.fill", 12, [](PlayerView &view) {
            view.player()->setMuted(!view.player()->isMuted());
        });
        content->addSubview(elapsed_);
        content->addSubview(remaining_);
        content->addSubview(timeline_);
        if (floating) {
            installPanel(content);
        } else {
            installBars(content);
        }
    }

    void update() override {
        PlayerControls::update();
        // How fast it goes is beside the button that makes it go so.
        const auto media = player();
        if (speedLabel_ && media) {
            const bool fast = media->isPlaying() && media->speed() > 1;
            speedLabel_->setText(fast ? std::to_string(std::lround(media->speed())) + "×" : "");
        }
    }

    protected:
    void layoutSubviews() override {
        const auto size = bounds().size;
        switch (style_) {
            case PlayerControlsStyle::Minimal:
                glass_->setFrame(
                    {(size.width - minimalSide) / 2,
                     (size.height - minimalSide) / 2,
                     minimalSide,
                     minimalSide}
                );
                glass_->setContinuousCornerRadius(minimalSide / 2);
                playButton_->setFrame({0, 0, minimalSide, minimalSide});
                break;
            case PlayerControlsStyle::Floating:
                layoutPanel(size);
                break;
            default:
                layoutBars(size);
                break;
        }
    }

    private:
    void changeTime(TapGestureRecognizer &) {
        showsRemaining_ = !showsRemaining_;
        update();
    }

    // Each click makes it faster, and playing is at its own speed again.
    std::shared_ptr<SymbolButton> makeFastButton(bool forward) {
        return makeButton(forward ? "forward.fill" : "backward.fill", 18, [forward](PlayerView &view) {
            // shortcut: it does not play backwards; it skips until a player can.
            if (!forward) {
                view.skip(-10);
                return;
            }
            const auto &media = view.player();
            media->setSpeed(
                media->isPlaying() && media->speed() >= 2 ? std::min(8.0, media->speed() * 2) : 2
            );
            media->play();
        });
    }

    void installPanel(const std::shared_ptr<View> &content) {
        speedLabel_ = makeTimeLabel(timeFont);
        content->addSubview(speedLabel_);
        content->addSubview(muteButton_);
        content->addSubview(volume_);
        const auto view = owner();
        addAuxiliary(view->allowsFullScreen() ? makeFullScreenButton(16) : nullptr, 20);
        addAuxiliary(view->routePicker() ? makeRouteButton(15.5) : nullptr, 23);
        const auto languages = [this] { return languageMenu(false, false); };
        if (languages()) {
            addAuxiliary(makeMenuButton("captions.bubble", 16.5, languages), 23);
        }
        if (moreMenu()) {
            addAuxiliary(makeMenuButton("chevron.forward.2", 16, [this] { return moreMenu(); }), 20);
        }
        // Only the ones that play are bright.
        muteButton_->setTintColor(Color::white().withAlphaComponent(quietAlpha));
        for (const auto &[button, width] : auxiliary_) {
            button->setTintColor(Color::white().withAlphaComponent(quietAlpha));
            content->addSubview(button);
        }
        const auto drag = std::make_shared<PanGestureRecognizer>();
        const auto self = std::static_pointer_cast<DesktopControls>(shared_from_this());
        drag->addTarget(self, &DesktopControls::dragPanel);
        glass_->addGestureRecognizer(drag);
    }

    // Null without anything in it.
    std::shared_ptr<Menu> moreMenu() {
        std::vector<std::shared_ptr<MenuElement>> elements;
        if (const auto view = owner(); view && view->pictureInPictureHandler()) {
            elements.push_back(
                Action::create(
                    Localization::text("Picture in Picture"), [weak = std::weak_ptr(view)](Action &) {
                        if (const auto view = weak.lock(); view && view->pictureInPictureHandler()) {
                            view->pictureInPictureHandler()();
                        }
                    }
                )
            );
        }
        if (const auto speeds = speedMenu(true)) {
            elements.push_back(speeds);
        }
        return elements.empty() ? nullptr : Menu::create(std::move(elements));
    }

    void installBars(const std::shared_ptr<View> &content) {
        const auto view = owner();
        const auto languages = [this] { return languageMenu(false, false); };
        if (languages()) {
            addAuxiliary(makeMenuButton("captions.bubble", 16.5, languages), 23);
        }
        const auto speeds = [this] { return speedMenu(false); };
        if (speeds()) {
            addAuxiliary(makeMenuButton("gauge.with.needle", 16.5, speeds), 19);
        }
        for (const auto &[button, width] : auxiliary_) {
            content->addSubview(button);
        }
        const auto addTop = [&](std::shared_ptr<SymbolButton> button, double width) {
            if (button) {
                top_.emplace_back(std::move(button), width);
            }
        };
        addTop(view->allowsFullScreen() ? makeFullScreenButton(16) : nullptr, 20);
        addTop(
            view->pictureInPictureHandler()
                ? makeButton("pip.enter", 16, [](PlayerView &view) { view.pictureInPictureHandler()(); })
                : nullptr,
            26
        );
        addTop(view->routePicker() ? makeRouteButton(15.5) : nullptr, 23);
        if (!top_.empty()) {
            topGlass_ = makeGlass(false);
            addSubview(topGlass_);
            for (const auto &[button, width] : top_) {
                topGlass_->contentView()->addSubview(button);
            }
        }
        volumeGlass_ = makeGlass(false);
        addSubview(volumeGlass_);
        volumeGlass_->contentView()->addSubview(volume_);
        volumeGlass_->contentView()->addSubview(muteButton_);
    }

    void addAuxiliary(std::shared_ptr<SymbolButton> button, double width) {
        if (button) {
            auxiliary_.emplace_back(std::move(button), width);
        }
    }

    // The buttons that end at `x`, centered on a line. Returns where the first one starts.
    static double layoutFromEnd(const auto &items, double x, double center, double spacing) {
        for (auto item = items.rbegin(); item != items.rend(); ++item) {
            x -= item->second;
            item->first->setFrame({x - spacing / 2, center - 15, item->second + spacing, 30});
            x -= spacing;
        }
        return items.empty() ? x : x + spacing;
    }

    void layoutTime(double start, double end, double center) {
        const auto media = player();
        const double duration = media ? media->duration() : 0;
        const double line = elapsed_->font().lineHeight();
        const double digits = duration >= 3600 ? 50 : duration >= 600 ? 34 : 27;
        const double elapsedWidth = isLive() ? 0 : digits;
        const double remainingWidth = digits + 8;
        elapsed_->setFrame({start, center - line / 2, elapsedWidth + 2, line});
        remaining_->setFrame({end - remainingWidth - 2, center - line / 2, remainingWidth + 2, line});
        const double left = start + elapsedWidth + (isLive() ? 0 : elapsedSpacing);
        timeline_->setFrame(
            {left,
             center - sliderHeight / 2,
             std::max(0.0, end - remainingWidth - timeSpacing - left),
             sliderHeight}
        );
    }

    void layoutPanel(lightmorph::Size size) {
        // Narrow videos have what fits of it.
        const double width = std::min(panelSize.width, size.width - 2 * barMargin);
        const auto offset = clampedOffset(size, width);
        glass_->setFrame(
            {(size.width - width) / 2 + offset.x,
             size.height - panelBottom - panelSize.height + offset.y,
             width,
             panelSize.height}
        );
        glass_->setContinuousCornerRadius(panelRadius);
        muteButton_->setFrame({panelInset - 2, panelTopRow - 15, 26, 30});
        volume_->setFrame({panelInset + 24, panelTopRow - sliderHeight / 2, 81, sliderHeight});
        const double middle = width / 2;
        playButton_->setFrame({middle - 21, panelTopRow - 17, 42, 34});
        skips_[0]->setFrame({middle - 58, panelTopRow - 15, 37, 30});
        skips_[1]->setFrame({middle + 21, panelTopRow - 15, 37, 30});
        const double line = speedLabel_->font().lineHeight();
        speedLabel_->setFrame({middle + 54, panelTopRow - line / 2, 20, line});
        layoutFromEnd(auxiliary_, width - panelInset, panelTopRow, auxiliarySpacing);
        layoutTime(panelInset, width - panelInset, panelTimeRow);
    }

    void layoutBars(lightmorph::Size size) {
        const double width = std::max(0.0, size.width - 2 * barMargin);
        const double center = barHeight / 2;
        glass_->setFrame({barMargin, size.height - barMargin - barHeight, width, barHeight});
        glass_->setContinuousCornerRadius(barHeight / 2);
        skips_[0]->setFrame({panelInset - 7, 3, 33, 30});
        playButton_->setFrame({panelInset + 28, 3, 33, 30});
        skips_[1]->setFrame({panelInset + 63, 3, 33, 30});
        const double end = layoutFromEnd(auxiliary_, width - panelInset, center, 10);
        layoutTime(panelInset + 109, auxiliary_.empty() ? end : end - 10, center);
        if (topGlass_) {
            double x = 9;
            for (const auto &[button, itemWidth] : top_) {
                button->setFrame({x - 4.5, 0, itemWidth + 9, barHeight});
                x += itemWidth + 9;
            }
            topGlass_->setFrame({barMargin, barMargin, x, barHeight});
            topGlass_->setContinuousCornerRadius(barHeight / 2);
        }
        const double volumeWidth = 201;
        volumeGlass_->setFrame({size.width - barMargin - volumeWidth, barMargin, volumeWidth, barHeight});
        volumeGlass_->setContinuousCornerRadius(barHeight / 2);
        // There is room for the volume beside the other buttons, or it is not there.
        volumeGlass_->setHidden(size.width < volumeWidth + 140);
        volume_->setFrame({24, center - sliderHeight / 2, 128, sliderHeight});
        muteButton_->setFrame({157, 3, 30, 30});
    }

    // Where it was dragged to, within the video.
    lightmorph::Point clampedOffset(lightmorph::Size size, double width) const {
        const double aside = std::max(0.0, (size.width - width) / 2 - barMargin);
        const double above = std::max(0.0, size.height - panelBottom - panelSize.height - barMargin);
        return {std::clamp(offset_.x, -aside, aside), std::clamp(offset_.y, -above, panelBottom - barMargin)};
    }

    void dragPanel(PanGestureRecognizer &gesture) {
        if (gesture.state() == GestureState::Began) {
            draggedFrom_ = clampedOffset(bounds().size, glass_->bounds().size.width);
            // What moves is the slider.
            drags_ = !isBusy();
        }
        if (!drags_) {
            return;
        }
        const auto moved = gesture.translationInView(shared_from_this()).value_or(lightmorph::Point{});
        offset_ = {draggedFrom_.x + moved.x, draggedFrom_.y + moved.y};
        stay();
        setNeedsLayout();
    }

    PlayerControlsStyle style_;
    std::shared_ptr<VisualEffectView> glass_;
    std::shared_ptr<VisualEffectView> topGlass_;
    std::shared_ptr<VisualEffectView> volumeGlass_;
    std::shared_ptr<SymbolButton> skips_[2];
    std::shared_ptr<Label> speedLabel_;
    std::vector<std::pair<std::shared_ptr<SymbolButton>, double>> auxiliary_;
    std::vector<std::pair<std::shared_ptr<SymbolButton>, double>> top_;
    lightmorph::Point offset_;
    lightmorph::Point draggedFrom_;
    bool drags_ = false;
};
} // namespace

std::shared_ptr<PlayerControls>
makeDesktopControls(const std::shared_ptr<PlayerView> &owner, PlayerControlsStyle style) {
    return std::make_shared<DesktopControls>(owner, style);
}
} // namespace morphglass::detail::player
