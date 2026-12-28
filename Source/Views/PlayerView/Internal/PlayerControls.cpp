//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/PlayerView/Internal/PlayerControls.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Source/Images/Internal/SymbolAccessibilityLabel.h"
#include "Morphglass/Controllers/RoutePickerController/RoutePickerController.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ranges>

namespace morphglass::detail::player {
namespace {
constexpr auto waitBeforeTurning = std::chrono::milliseconds(500);

const Color &timeColor() {
    static const Color color = Color::white().withAlphaComponent(0.42);
    return color;
}

std::string speedName(double speed) {
    char text[16];
    std::snprintf(text, sizeof text, "%g×", speed);
    return text;
}
} // namespace

std::string timeText(double seconds, double duration, bool remaining) {
    const auto whole = static_cast<long>(std::max(0.0, std::isfinite(seconds) ? seconds : 0));
    const long hours = whole / 3600;
    const long minutes = whole / 60 % 60;
    const char *sign = remaining ? "\u2212" : "";
    char text[32];
    if (duration >= 3600) {
        std::snprintf(text, sizeof text, "%s%ld:%02ld:%02ld", sign, hours, minutes, whole % 60);
    } else {
        std::snprintf(
            text, sizeof text, duration >= 600 ? "%s%02ld:%02ld" : "%s%ld:%02ld", sign, minutes, whole % 60
        );
    }
    return text;
}

double widestTime(const Label &label, const std::string &text) {
    Label sample;
    sample.setFont(label.font());
    double width = 0;
    for (char digit = '0'; digit <= '9'; ++digit) {
        auto digits = text;
        std::ranges::replace_if(digits, [](char c) { return c >= '0' && c <= '9'; }, digit);
        sample.setText(digits);
        width = std::max(width, std::ceil(sample.sizeThatFits({1000, 100}).width));
    }
    return width;
}

std::shared_ptr<SymbolButton>
SymbolButton::create(std::string_view symbol, double pointSize, ImageSymbolWeight weight) {
    const auto button = std::make_shared<SymbolButton>();
    button->symbol_ = symbol;
    button->pointSize_ = pointSize;
    button->weight_ = weight;
    button->image_ = std::make_shared<ImageView>(button->image());
    button->image_->setUserInteractionEnabled(false);
    button->addSubview(button->image_);
    button->setTintColor(Color::white());
    return button;
}

std::shared_ptr<const Image> SymbolButton::image() const {
    return Image::systemNamed(symbol_, ImageSymbolConfiguration::withPointSize(pointSize_, weight_));
}

std::string SymbolButton::defaultAccessibilityLabel() const {
    const auto label = Button::defaultAccessibilityLabel();
    return label.empty() ? symbolAccessibilityLabel(symbol_) : label;
}

void SymbolButton::setSymbol(std::string_view symbol) {
    if (symbol_ == symbol) {
        return;
    }
    symbol_ = symbol;
    const auto next = image();
    if (next && window()) {
        image_->setSymbolImage(next, SymbolReplaceTransition::DownUp, {.speed = 1.6});
    } else {
        image_->setImage(next);
    }
    setNeedsLayout();
}

void SymbolButton::layoutSubviews() {
    Button::layoutSubviews();
    const auto size = image_->sizeThatFits(bounds().size);
    const auto area = bounds().size;
    View::performWithoutAnimation([&] {
        image_->setBounds({0, 0, size.width, size.height});
        image_->setCenter({area.width / 2, area.height / 2});
    });
}

void SymbolButton::stateDidChange() {
    Button::stateDidChange();
    if (image_) {
        image_->setAlpha(isEnabled() ? 1 : 0.4);
        if (pressedColor_) {
            image_->setTintColor(isHighlighted() ? pressedColor_ : std::nullopt);
        }
    }
}

std::shared_ptr<MediaPlayer> PlayerControls::player() const {
    const auto view = owner();
    return view ? view->player() : nullptr;
}

bool PlayerControls::fillsScreen() const {
    const auto view = owner();
    return view && view->fillsScreen_;
}

void PlayerControls::stay() {
    if (const auto view = owner()) {
        view->keepControls();
    }
}

void PlayerControls::updateDimming() {
    if (const auto view = owner()) {
        view->applyControlsVisibility(true);
    }
}

bool PlayerControls::isLive() const {
    const auto media = player();
    return media && std::isinf(media->duration());
}

std::shared_ptr<View> PlayerControls::hitTest(lightmorph::Point point) {
    const auto hit = View::hitTest(point);
    return hit.get() == this ? nullptr : hit;
}

std::shared_ptr<VisualEffectView> PlayerControls::makeGlass(bool interactive) {
    const auto effect = GlassEffect::effectWithStyle(GlassEffectStyle::Regular);
    effect->setInteractive(interactive);
    return std::make_shared<VisualEffectView>(effect);
}

std::shared_ptr<SymbolButton> PlayerControls::makeButton(
    std::string_view symbol,
    double pointSize,
    std::function<void(PlayerView &)> action,
    ImageSymbolWeight weight
) {
    const auto button = SymbolButton::create(symbol, pointSize, weight);
    if (action) {
        button->setAction([owner = owner_, action = std::move(action)](auto) {
            if (const auto view = owner.lock()) {
                view->keepControls();
                action(*view);
            }
        });
    }
    return button;
}

std::shared_ptr<SymbolButton> PlayerControls::makeMenuButton(
    std::string_view symbol, double pointSize, std::function<std::shared_ptr<Menu>()> menu
) {
    const auto button = makeButton(symbol, pointSize);
    button->setMenu(menu());
    button->setShowsMenuAsPrimaryAction(true);
    menuButtons_.push_back({button, std::move(menu)});
    return button;
}

std::shared_ptr<SymbolButton>
PlayerControls::makeSkipButton(bool forward, int seconds, double pointSize, ImageSymbolWeight weight) {
    const auto symbol = std::string(forward ? "goforward." : "gobackward.") + std::to_string(seconds);
    const auto button = makeButton(symbol, pointSize, {}, weight);
    button->setAccessibilityLabel(
        Localization::text(
            forward ? "Skip Forward %1 Seconds" : "Skip Back %1 Seconds", {std::to_string(seconds)}
        )
    );
    const std::weak_ptr<ImageView> image = button->symbolView();
    button->setAction([owner = owner_, image, forward, seconds](auto) {
        if (const auto view = owner.lock()) {
            view->skip(forward ? seconds : -seconds);
        }
        if (const auto arrow = image.lock()) {
            arrow->addSymbolEffect(SymbolEffect::rotate(forward), {.speed = 1.5, .repeatCount = 1});
        }
    });
    return button;
}

std::shared_ptr<SymbolButton> PlayerControls::makeFullScreenButton(double pointSize) {
    return makeButton(
        fillsScreen() ? "arrow.down.right.and.arrow.up.left" : "arrow.up.left.and.arrow.down.right",
        pointSize,
        [](PlayerView &view) { view.setFullScreen(!view.isFullScreen()); }
    );
}

std::shared_ptr<SymbolButton> PlayerControls::makeRouteButton(double pointSize) {
    const auto button = makeButton("airplay.video", pointSize, {}, ImageSymbolWeight::Regular);
    const std::weak_ptr<View> source = button;
    button->setAction([owner = owner_, source](auto) {
        const auto view = owner.lock();
        const auto controller = view ? view->viewControllerForAncestor() : nullptr;
        if (controller && view->routePicker() && !controller->presentedViewController()) {
            view->keepControls();
            view->routePicker()->setSourceView(source.lock());
            controller->present(view->routePicker(), true);
        }
    });
    return button;
}

std::shared_ptr<Label> PlayerControls::makeTimeLabel(double fontSize) {
    const auto label = std::make_shared<Label>();
    label->setFont(Font::systemFont(fontSize, FontWeight::Medium));
    label->setTextColor(timeColor());
    return label;
}

double PlayerControls::widthOfTime(const Label &label, const std::string &text) {
    const auto [known, added] = widths_.try_emplace(text);
    if (added) {
        known->second = widestTime(label, text);
    }
    return known->second;
}

std::shared_ptr<Slider> PlayerControls::makeTimeline(SliderStyle style) {
    const auto slider = std::make_shared<Slider>();
    slider->setSliderStyle(style);
    // AVPlayerViewController's is thicker than a slider alone, and grows less.
    slider->setThumblessTrack(8, 1.27);
    slider->setAccessibilityLabel(Localization::text("Position"));
    slider->setMinimumTrackTintColor(Color::white().withAlphaComponent(0.9));
    slider->setMaximumTrackTintColor(Color::white().withAlphaComponent(0.33));
    const std::weak_ptr<Slider> weak = slider;
    slider->setAction([owner = owner_, weak](auto) {
        const auto view = owner.lock();
        const auto slider = weak.lock();
        const auto media = view ? view->player() : nullptr;
        if (slider && media && std::isfinite(media->duration())) {
            view->keepControls();
            media->seek(slider->value() * media->duration());
        }
    });
    return slider;
}

std::shared_ptr<Slider> PlayerControls::makeVolumeSlider(SliderStyle style) {
    const auto slider = std::make_shared<Slider>();
    slider->setSliderStyle(style);
    slider->setMinimumTrackTintColor(Color::white());
    slider->setAccessibilityLabel(Localization::text("Volume"));
    const std::weak_ptr<Slider> weak = slider;
    slider->setAction([owner = owner_, weak](auto) {
        const auto view = owner.lock();
        const auto slider = weak.lock();
        if (slider && view && view->player()) {
            view->keepControls();
            view->player()->setMuted(false);
            view->player()->setVolume(slider->value());
        }
    });
    return slider;
}

std::shared_ptr<Menu> PlayerControls::speedMenu(bool nested, std::string title) {
    const auto view = owner();
    const auto media = player();
    if (!view || !media || view->speeds().empty()) {
        return nullptr;
    }
    auto speeds = view->speeds();
    std::ranges::sort(speeds, std::greater<>());
    std::vector<std::shared_ptr<MenuElement>> elements;
    for (const double speed : speeds) {
        const auto action = Action::create(speedName(speed), [owner = owner_, speed](Action &) {
            if (const auto view = owner.lock(); view && view->player()) {
                view->player()->setSpeed(speed);
            }
        });
        action->setState(speed == media->speed() ? MenuElementState::On : MenuElementState::Off);
        elements.push_back(action);
    }
    return Menu::create(
        nested ? Localization::text("Playback Speed") : std::move(title),
        nested ? Image::systemNamed("gauge.with.needle") : nullptr,
        {},
        MenuOptions::SingleSelection,
        std::move(elements)
    );
}

std::shared_ptr<Menu> PlayerControls::languageMenu(bool nested, bool turnsOn) {
    const auto media = player();
    if (!media) {
        return nullptr;
    }
    std::vector<std::shared_ptr<MenuElement>> groups;
    const auto addGroup = [&](std::string title, std::vector<std::shared_ptr<MenuElement>> actions) {
        groups.push_back(
            Menu::create(
                std::move(title),
                nullptr,
                {},
                MenuOptions::DisplayInline | MenuOptions::SingleSelection,
                std::move(actions)
            )
        );
    };
    const auto addAction =
        [&](auto &actions, const std::string &name, bool chosen, std::function<void(MediaPlayer &)> choose) {
            const auto action = Action::create(name, [owner = owner_, choose = std::move(choose)](Action &) {
                if (const auto view = owner.lock(); view && view->player()) {
                    choose(*view->player());
                }
            });
            action->setState(chosen ? MenuElementState::On : MenuElementState::Off);
            actions.push_back(action);
        };
    const auto turnOff = [](MediaPlayer &media) { media.selectSubtitles(std::nullopt); };
    if (const auto names = media->subtitles(); !names.empty()) {
        std::vector<std::shared_ptr<MenuElement>> actions;
        const auto selected = media->selectedSubtitles();
        if (turnsOn) {
            const size_t last = lastSubtitles_ =
                std::min(selected.value_or(lastSubtitles_), names.size() - 1);
            addAction(actions, Localization::text("On"), selected.has_value(), [last](MediaPlayer &media) {
                media.selectSubtitles(last);
            });
            addAction(actions, Localization::text("Off"), !selected, turnOff);
            addGroup(Localization::text("Subtitles"), std::move(actions));
            if (names.size() > 1) {
                std::vector<std::shared_ptr<MenuElement>> languages;
                for (size_t index = 0; index < names.size(); ++index) {
                    addAction(languages, names[index], last == index, [index](MediaPlayer &media) {
                        media.selectSubtitles(index);
                    });
                }
                const auto language = Menu::create(
                    Localization::text("Language"),
                    nullptr,
                    {},
                    MenuOptions::SingleSelection,
                    std::move(languages)
                );
                language->setSubtitle(names[last]);
                groups.push_back(language);
            }
        } else {
            addAction(actions, Localization::text("Off"), !selected, turnOff);
            for (size_t index = 0; index < names.size(); ++index) {
                addAction(actions, names[index], selected == index, [index](MediaPlayer &media) {
                    media.selectSubtitles(index);
                });
            }
            addGroup(Localization::text("Subtitles"), std::move(actions));
        }
    }
    if (const auto names = media->audioTracks(); names.size() > 1) {
        std::vector<std::shared_ptr<MenuElement>> actions;
        for (size_t index = 0; index < names.size(); ++index) {
            addAction(
                actions, names[index], media->selectedAudioTrack() == index, [index](MediaPlayer &media) {
                    media.selectAudioTrack(index);
                }
            );
        }
        addGroup(Localization::text("Audio"), std::move(actions));
    }
    if (groups.empty()) {
        return nullptr;
    }
    return Menu::create(
        nested ? Localization::text("Languages") : "",
        nested ? Image::systemNamed("captions.bubble") : nullptr,
        {},
        MenuOptions::None,
        std::move(groups)
    );
}

std::string PlayerControls::volumeSymbol() const {
    const auto media = player();
    if (!media || media->isMuted() || media->volume() <= 0) {
        return "speaker.slash.fill";
    }
    return media->volume() < 0.5 ? "speaker.wave.1.fill" : "speaker.wave.3.fill";
}

bool PlayerControls::isBusy() const {
    return (timeline_ && timeline_->isTracking()) || (volume_ && volume_->isTracking()) || hasOpenMenu();
}

bool PlayerControls::hasOpenMenu() const {
    return std::ranges::any_of(menuButtons_, [](const MenuButton &item) {
        const auto button = item.button.lock();
        return button && button->isMenuPresented();
    });
}

void PlayerControls::updateWaiting(const MediaPlayer &media) {
    const auto now = std::chrono::steady_clock::now();
    waitsSince_ = media.isWaiting() ? std::optional(waitsSince_.value_or(now)) : std::nullopt;
    const bool turns = waitsSince_ && now - *waitsSince_ > waitBeforeTurning;
    if (!playButton_ || turns == (spinner_ != nullptr)) {
        return;
    }
    playButton_->symbolView()->setHidden(turns);
    if (!turns) {
        spinner_->removeFromSuperview();
        spinner_.reset();
        return;
    }
    const auto size = playButton_->bounds().size;
    spinner_ = std::make_shared<ActivityIndicatorView>(
        size.height > 60 ? ActivityIndicatorViewStyle::Large : ActivityIndicatorViewStyle::Medium
    );
    spinner_->setColor(Color::white());
    spinner_->setUserInteractionEnabled(false);
    spinner_->setFrame({0, 0, size.width, size.height});
    spinner_->startAnimating();
    playButton_->addSubview(spinner_);
}

void PlayerControls::update() {
    const auto media = player();
    if (!media) {
        return;
    }
    const auto choice = std::tuple(media->speed(), media->selectedSubtitles(), media->selectedAudioTrack());
    if (choice_ != choice && !hasOpenMenu()) {
        choice_ = choice;
        for (const auto &item : menuButtons_) {
            if (const auto button = item.button.lock()) {
                button->setMenu(item.menu());
            }
        }
    }
    updateWaiting(*media);
    if (playButton_) {
        playButton_->setSymbol(media->isPlaying() ? "pause.fill" : "play.fill");
    }
    if (muteButton_) {
        muteButton_->setSymbol(volumeSymbol());
    }
    if (volume_ && !volume_->isTracking()) {
        volume_->setValue(media->isMuted() ? 0 : static_cast<float>(media->volume()));
    }
    const double duration = media->duration();
    const bool knows = std::isfinite(duration) && duration > 0;
    // The player can take a while to arrive where the finger is.
    const double time =
        timeline_ && timeline_->isTracking() && knows ? timeline_->value() * duration : media->currentTime();
    const auto setText = [](const std::shared_ptr<Label> &label, const std::string &text) {
        if (label && label->text() != text) {
            label->setText(text);
        }
    };
    setText(elapsed_, isLive() ? "" : timeText(time, duration));
    setText(
        remaining_,
        isLive()          ? Localization::text("LIVE")
        : showsRemaining_ ? timeText(knows ? std::ceil(duration - time) : 0, duration, true)
                          : timeText(duration, duration)
    );
    if (timeline_) {
        timeline_->setEnabled(knows);
        if (!timeline_->isTracking()) {
            timeline_->setValue(isLive() ? 1 : knows ? static_cast<float>(time / duration) : 0);
        }
    }
}
} // namespace morphglass::detail::player
