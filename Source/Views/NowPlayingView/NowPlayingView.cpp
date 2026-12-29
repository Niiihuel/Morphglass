//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/NowPlayingView/NowPlayingView.h"
#include "Morphglass/Animation/Animation.h"
#include "Morphglass/Controllers/RoutePickerController/RoutePickerController.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Morphglass/Views/BackgroundExtensionView/BackgroundExtensionView.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/Slider/Slider.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/Views/WaveformView/WaveformView.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include "Scene/BackdropLayer.h"
#include "Scene/GradientLayer.h"
#include "Scene/VariableBlurFilter.h"
#include "Source/Views/NowPlayingView/Internal/MarqueeLabel.h"
#include "Source/Views/PlayerView/Internal/PlayerControls.h"
#include <algorithm>
#include <cmath>

namespace morphglass {
using detail::nowPlaying::MarqueeLabel;
using detail::player::SymbolButton;
using detail::player::timeText;

namespace {
// Measured on pictures of the lock screen of iOS 27, and of iOS 26 for the large picture.
constexpr double cornerRadius = 32;
constexpr double textSpacing = 8;
constexpr double timeSpacing = 8.5;
constexpr double buttonSide = 56;
constexpr double sliderHeight = 34;
constexpr double quietX = 16.5;
constexpr double volumeLeading = 38.4;
constexpr double volumeTrailing = 48;
constexpr double loudTrailing = 16.7;
constexpr double volumeRow = 41;
constexpr double clearWidth = 90;
constexpr double clearSpacing = 8;
constexpr double openOffset = clearWidth + clearSpacing;

// The middle of each line of the card: without the small picture, the ones above come closer together.
struct Lines {
    double title;
    double artist;
    double time;
    double buttons;
    double height;
    double heightWithVolume;
};

struct Metrics {
    double artworkInset;
    double artworkSide;
    double artworkCornerRadius;
    double textX;
    double textSize;
    double artistSize;
    float artistAlpha;
    double waveformTrailing;
    double timeInset;
    double timelineHeight;
    double trackSpacing;
    double trackSymbol;
    double playSymbol;
    double edgeButtonCenter;
    Lines small;
    Lines large;
};

constexpr Lines large{22.8, 43.5, 63.8, 104.8, 139, 171.3};
constexpr Metrics lockScreen{
    14, 56, 8, 82, 17, 17, 0.5F, 25, 21, 7, 76.4, 27, 38, 36, {32, 52.9, 89.7, 130.7, 165, 197.2}, large
};
// On a video of iOS 27 with the phone on its side, where the island opens at the width of its content.
constexpr Metrics island{
    20, 60, 10, 96.5, 15, 15, 0.5F, 24, 22, 6, 61.6, 28, 31, 40, {40.5, 61, 103, 142, 183, 215.2}, large
};

// On the Control Center of macOS 26.
constexpr Lines tileLines{71.5, 88, 0, 111, 140, 140};
constexpr Metrics tile{14, 40, 8, 14, 12, 11, 0.33F, 14, 0, 6, 40, 20.5, 20, 0, tileLines, tileLines};
constexpr double tileButtonAlpha = 0.33;

const Metrics &metricsFor(NowPlayingStyle style) {
    return style == NowPlayingStyle::LockScreen ? lockScreen
           : style == NowPlayingStyle::Island   ? island
                                                : tile;
}

// White in the dark style that the view has until somebody gives it another.
Color white(double alpha) {
    return Color::label().withAlphaComponent(alpha);
}

std::shared_ptr<ImageView> makeSymbol(std::string_view name, double pointSize) {
    const auto view = std::make_shared<ImageView>(
        Image::systemNamed(name, ImageSymbolConfiguration::withPointSize(pointSize))
    );
    view->setTintColor(white(0.4));
    view->setUserInteractionEnabled(false);
    return view;
}

std::shared_ptr<Slider> makeSlider(double filled, double height) {
    const auto slider = std::make_shared<Slider>();
    slider->setSliderStyle(SliderStyle::Thumbless);
    slider->setThumblessTrack(height, 2.4);
    slider->setMinimumTrackTintColor(white(filled));
    slider->setMaximumTrackTintColor(white(0.14));
    return slider;
}

std::shared_ptr<VisualEffectView> makeGlass() {
    const auto glass =
        std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(GlassEffectStyle::Clear));
    glass->setContinuousCornerRadius(cornerRadius);
    return glass;
}

void placeAt(View &view, double x, double y, lightmorph::Size size) {
    view.setFrame({x - size.width / 2, y - size.height / 2, size.width, size.height});
}

// Blurs an edge of the picture more and more towards what goes on after it, which is blurred.
class SoftEdge final : public View {
    public:
    SoftEdge(lightmorph::Point start, lightmorph::Point end) {
        setUserInteractionEnabled(false);
        mask_->setStartPoint(start);
        mask_->setEndPoint(end);
        mask_->setColors({{0, 0, 0, 0}, {0, 0, 0, 1}, {0, 0, 0, 1}, {0, 0, 0, 0}});
        mask_->setLocations(std::vector<double>{0, inside / (inside + outside), 0.9, 1});
        mask_->setCompositesInParent(false);
        backdrop_->setScale(0.5);
        backdrop_->addSublayer(mask_);
        // Its radius is half of the other's, for the same blur.
        blur_->setRadius(5);
        blur_->setMask(mask_);
        blur_->setNormalizesEdges(true);
        blur_->setFade(true);
        backdrop_->setFilters({blur_});
        layer()->addSublayer(backdrop_);
    }

    // How much of it is over the picture, and past its edge.
    static constexpr double inside = 90;
    static constexpr double outside = 30;

    protected:
    void layoutSubviews() override {
        const auto size = bounds().size;
        for (const auto &layer :
             {std::shared_ptr<lightmorph::Layer>(backdrop_), std::shared_ptr<lightmorph::Layer>(mask_)}) {
            layer->setBounds({0, 0, size.width, size.height});
            layer->setPosition({size.width / 2, size.height / 2});
        }
    }

    private:
    std::shared_ptr<lightmorph::BackdropLayer> backdrop_ = std::make_shared<lightmorph::BackdropLayer>();
    std::shared_ptr<lightmorph::GradientLayer> mask_ = std::make_shared<lightmorph::GradientLayer>();
    std::shared_ptr<lightmorph::VariableBlurFilter> blur_ =
        std::make_shared<lightmorph::VariableBlurFilter>();
};
} // namespace

NowPlayingView::~NowPlayingView() {
    if (backdrop_) {
        backdrop_->removeFromSuperview();
    }
}

std::shared_ptr<NowPlayingView>
NowPlayingView::create(std::shared_ptr<MediaPlayer> player, NowPlayingStyle style) {
    const auto view = std::make_shared<NowPlayingView>();
    view->style_ = style;
    view->install();
    view->setPlayer(std::move(player));
    return view;
}

void NowPlayingView::install() {
    // Its text is white whatever is behind.
    setOverrideUserInterfaceStyle(UserInterfaceStyle::Dark);
    const Metrics &metrics = metricsFor(style_);
    const auto self = std::static_pointer_cast<NowPlayingView>(shared_from_this());
    const std::weak_ptr<NowPlayingView> weak = self;
    const auto act = [weak](auto action) {
        return [weak, action](auto) {
            if (const auto view = weak.lock()) {
                action(*view);
            }
        };
    };

    clearGlass_ = makeGlass();
    clearGlass_->setHidden(true);
    clearButton_ = std::make_shared<Button>();
    clearButton_->setTitle(Localization::text("Clear"), ControlState::Normal);
    clearButton_->setTitleColor(Color::white(), ControlState::Normal);
    clearButton_->titleLabel()->setFont(Font::systemFont(15));
    clearButton_->setAction(act([](NowPlayingView &view) { view.clear(); }));
    clearGlass_->contentView()->addSubview(clearButton_);
    addSubview(clearGlass_);

    card_ = makeGlass();
    if (style_ != NowPlayingStyle::LockScreen) {
        card_->setEffect(nullptr);
    }
    addSubview(card_);
    artwork_ = std::make_shared<ImageView>();
    artwork_->layer()->setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
    artwork_->setClipsToBounds(true);
    artwork_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    artwork_->layer()->setCornerRadius(metrics.artworkCornerRadius);
    const auto artworkTap = std::make_shared<TapGestureRecognizer>();
    artworkTap->addTarget(self, &NowPlayingView::toggleArtwork);
    artwork_->addGestureRecognizer(artworkTap);
    artwork_->setUserInteractionEnabled(false);

    title_ = std::make_shared<MarqueeLabel>(Font::systemFont(metrics.textSize, FontWeight::Semibold));
    title_->install();
    artist_ = std::make_shared<MarqueeLabel>(Font::systemFont(metrics.artistSize));
    artist_->install();
    artist_->setAlpha(metrics.artistAlpha);
    waveform_ = WaveformView::create();

    elapsed_ = std::make_shared<Label>();
    remaining_ = std::make_shared<Label>();
    remaining_->setTextAlignment(TextAlignment::Right);
    for (const auto &label : {elapsed_, remaining_}) {
        label->setFont(Font::systemFont(11, FontWeight::Medium));
        label->setTextColor(white(0.5));
    }
    timeline_ = makeSlider(0.9, metrics.timelineHeight);
    timeline_->setAccessibilityLabel(Localization::text("Position"));
    timeline_->setAction(act([](NowPlayingView &view) {
        const auto &media = view.player_;
        if (media && std::isfinite(media->duration())) {
            media->seek(view.timeline_->value() * media->duration());
        }
    }));

    const auto makeButton = [&](std::string_view symbol, double pointSize, auto action) {
        const auto button = SymbolButton::create(symbol, pointSize);
        button->setAction(act(action));
        return button;
    };
    favoriteButton_ = makeButton("star", 19, [](NowPlayingView &view) {
        view.setFavorite(!view.favorite_);
        view.favoriteHandler_(view.favorite_);
    });
    const auto move = [](bool forward) {
        return [forward](NowPlayingView &view) {
            const auto &button = forward ? view.forward_ : view.backward_;
            if (view.skipInterval_ && view.player_) {
                const double time = view.player_->currentTime() + (forward ? 1 : -1) * *view.skipInterval_;
                view.player_->seek(std::clamp(time, 0.0, view.player_->duration()));
                button->symbolView()->addSymbolEffect(
                    SymbolEffect::rotate(forward), {.speed = 1.5, .repeatCount = 1}
                );
            } else if (view.trackHandler_) {
                button->symbolView()->addSymbolEffect(SymbolEffect::bounce(), {.repeatCount = 1});
                // It may set another one for the next song.
                const auto handler = view.trackHandler_;
                handler(forward);
            }
        };
    };
    backward_ = makeButton("backward.fill", metrics.trackSymbol, move(false));
    playButton_ = makeButton("play.fill", metrics.playSymbol, [](NowPlayingView &view) {
        if (const auto media = view.player_) {
            media->isPlaying() ? media->pause() : media->play();
        }
    });
    forward_ = makeButton("forward.fill", metrics.trackSymbol, move(true));
    routeButton_ = makeButton("airplay.audio", 19, [](NowPlayingView &view) { view.presentRoutes(); });
    for (const auto &button : {favoriteButton_, routeButton_}) {
        button->setTintColor(white(0.5));
    }

    quiet_ = makeSymbol("speaker.fill", 11);
    loud_ = makeSymbol("speaker.wave.3.fill", 11);
    volume_ = makeSlider(0.6, metrics.timelineHeight);
    volume_->setAccessibilityLabel(Localization::text("Volume"));
    volume_->setAction(act([](NowPlayingView &view) {
        if (view.player_) {
            view.player_->setMuted(false);
            view.player_->setVolume(view.volume_->value());
        }
    }));

    for (const std::shared_ptr<View> &part : std::initializer_list<std::shared_ptr<View>>{
             artwork_,
             title_,
             artist_,
             waveform_,
             elapsed_,
             remaining_,
             timeline_,
             favoriteButton_,
             backward_,
             playButton_,
             forward_,
             routeButton_,
             quiet_,
             loud_,
             volume_
         }) {
        card_->contentView()->addSubview(part);
    }
    if (style_ == NowPlayingStyle::Tile) {
        for (const std::shared_ptr<View> &part : std::initializer_list<std::shared_ptr<View>>{
                 waveform_, elapsed_, remaining_, timeline_, quiet_, loud_, volume_
             }) {
            part->setHidden(true);
        }
        for (const auto &button : {backward_, playButton_, forward_}) {
            button->setTintColor(white(tileButtonAlpha));
            button->setPressedColor(white(1));
        }
    }

    pan_ = std::make_shared<PanGestureRecognizer>();
    pan_->addTarget(self, &NowPlayingView::panned);
    // To the sides, and only to the left while it is closed. What it moved until now is not counted, and can
    // be nothing.
    pan_->setShouldBegin([weak] {
        const auto view = weak.lock();
        const auto velocity = view ? view->pan_->velocity() : lightmorph::Point{};
        return std::abs(velocity.x) > std::abs(velocity.y) && (velocity.x < 0 || view->offset_ > 0);
    });
    pan_->setEnabled(false);
    addGestureRecognizer(pan_);
    closeTap_ = std::make_shared<TapGestureRecognizer>();
    closeTap_->addTarget(self, &NowPlayingView::close);
    closeTap_->setEnabled(false);
    addGestureRecognizer(closeTap_);
    updateButtons();
}

void NowPlayingView::setPlayer(std::shared_ptr<MediaPlayer> player) {
    if (player_ == player) {
        return;
    }
    player_ = std::move(player);
    if (player_) {
        const auto self = std::static_pointer_cast<NowPlayingView>(shared_from_this());
        const std::weak_ptr<NowPlayingView> weak = self;
        player_->addObserver(self, [weak, media = player_.get()] {
            if (const auto view = weak.lock(); view && view->player_.get() == media) {
                view->update();
                view->setNeedsAnimationUpdate();
            }
        });
    }
    update();
    setNeedsAnimationUpdate();
}

void NowPlayingView::setNowPlaying(
    std::shared_ptr<const Image> artwork, std::string title, std::string artist
) {
    artwork_->setImage(artwork);
    if (backdrop_) {
        std::static_pointer_cast<ImageView>(backdrop_->contentView())->setImage(artwork);
    }
    title_->setText(title);
    artist_->setText(artist);
    setNeedsLayout();
}

void NowPlayingView::setWaveformLevelSource(std::function<WaveformView::Levels()> source) {
    waveform_->setLevelSource(std::move(source));
}

void NowPlayingView::setWaveformColor(std::optional<Color> color) {
    waveform_->setColor(std::move(color));
}

void NowPlayingView::setArtistOpacity(float opacity) {
    artist_->setAlpha(opacity);
}

void NowPlayingView::setTrackHandler(std::function<void(bool)> handler) {
    trackHandler_ = std::move(handler);
    updateButtons();
}

void NowPlayingView::setSkipInterval(std::optional<int> seconds) {
    skipInterval_ = seconds;
    updateButtons();
}

void NowPlayingView::setFavorite(bool favorite) {
    favorite_ = favorite;
    favoriteButton_->setSymbol(favorite ? "star.fill" : "star");
}

void NowPlayingView::setFavoriteHandler(std::function<void(bool)> handler) {
    favoriteHandler_ = std::move(handler);
    updateButtons();
}

void NowPlayingView::setRoutePicker(std::shared_ptr<RoutePickerController> picker) {
    routePicker_ = std::move(picker);
    updateButtons();
}

void NowPlayingView::updateButtons() {
    const auto name = [&](bool forward) {
        return skipInterval_ ? (forward ? "goforward." : "gobackward.") + std::to_string(*skipInterval_)
                             : std::string(forward ? "forward.fill" : "backward.fill");
    };
    backward_->setSymbol(name(false));
    forward_->setSymbol(name(true));
    for (const auto &button : {backward_, forward_}) {
        button->setEnabled(skipInterval_ || trackHandler_);
    }
    const bool hasRoom = style_ != NowPlayingStyle::Tile;
    favoriteButton_->setHidden(!favoriteHandler_ || !hasRoom);
    routeButton_->setHidden(!routePicker_ || !hasRoom);
}

void NowPlayingView::setShowsVolume(bool shows, bool animated) {
    if (showsVolume_ == shows) {
        return;
    }
    const auto change = [&] {
        showsVolume_ = shows;
        setNeedsLayout();
        if (const auto view = superview()) {
            view->setNeedsLayout();
            view->layoutIfNeeded();
        }
        layoutIfNeeded();
    };
    if (animated && window()) {
        Animation::smooth().perform(change);
    } else {
        change();
    }
}

void NowPlayingView::setArtworkContainer(const std::shared_ptr<View> &container) {
    if (backdrop_) {
        setArtworkExpanded(false, false);
    }
    container_ = container;
    artwork_->setUserInteractionEnabled(container != nullptr);
}

void NowPlayingView::setArtworkExpansionHandler(std::function<void(bool)> handler) {
    expansionHandler_ = std::move(handler);
}

// All of its container, or where the small picture is.
void NowPlayingView::placeArtwork(bool expanded) {
    const auto container = container_.lock();
    if (!container || !backdrop_) {
        return;
    }
    const Metrics &metrics = metricsFor(style_);
    const auto all = container->bounds().size;
    const auto origin = convertPointToView({metrics.artworkInset - offset_, metrics.artworkInset}, container)
                            .value_or(lightmorph::Point{});
    const auto frame = expanded
                           ? lightmorph::Rect{0, 0, all.width, all.height}
                           : lightmorph::Rect{origin.x, origin.y, metrics.artworkSide, metrics.artworkSide};
    // The middle of what is left above the card.
    const double above =
        expanded ? std::max(0.0, convertPointToView({0, 0}, container).value_or(lightmorph::Point{}).y)
                 : metrics.artworkSide;
    const double side = expanded ? std::min(all.width, above) : metrics.artworkSide;
    backdrop_->setFrame(frame);
    backdrop_->layer()->setCornerRadius(expanded ? 0 : metrics.artworkCornerRadius);
    const lightmorph::Rect picture{(frame.size.width - side) / 2, (above - side) / 2, side, side};
    backdrop_->contentView()->setFrame(picture);
    const double right = picture.origin.x + side;
    const double bottom = picture.origin.y + side;
    constexpr double length = SoftEdge::inside + SoftEdge::outside;
    const std::array<lightmorph::Rect, 4> edges{{
        {0, picture.origin.y - SoftEdge::outside, frame.size.width, length},
        {0, bottom - SoftEdge::inside, frame.size.width, length},
        {picture.origin.x - SoftEdge::outside, 0, length, frame.size.height},
        {right - SoftEdge::inside, 0, length, frame.size.height},
    }};
    const std::array<bool, 4> goOn{
        picture.origin.y > 0, bottom < frame.size.height, picture.origin.x > 0, right < frame.size.width
    };
    for (size_t index = 0; index < edges.size(); ++index) {
        softEdges_[index]->setFrame(edges[index]);
        softEdges_[index]->setAlpha(expanded && goOn[index] ? 1 : 0);
    }
}

void NowPlayingView::setArtworkExpanded(bool expanded, bool animated) {
    const auto container = container_.lock();
    if (expanded_ == expanded || (expanded && !container)) {
        return;
    }
    if (expanded) {
        const auto picture = std::make_shared<ImageView>(artwork_->image());
        picture->layer()->setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
        picture->setClipsToBounds(true);
        const auto backdrop = BackgroundExtensionView::create(picture);
        backdrop->setAutomaticallyPlacesContentView(false);
        const auto tap = std::make_shared<TapGestureRecognizer>();
        tap->addTarget(
            std::static_pointer_cast<NowPlayingView>(shared_from_this()), &NowPlayingView::toggleArtwork
        );
        backdrop->addGestureRecognizer(tap);
        softEdges_ = {
            std::make_shared<SoftEdge>(lightmorph::Point{0.5, 1}, lightmorph::Point{0.5, 0}),
            std::make_shared<SoftEdge>(lightmorph::Point{0.5, 0}, lightmorph::Point{0.5, 1}),
            std::make_shared<SoftEdge>(lightmorph::Point{1, 0.5}, lightmorph::Point{0, 0.5}),
            std::make_shared<SoftEdge>(lightmorph::Point{0, 0.5}, lightmorph::Point{1, 0.5}),
        };
        for (const auto &edge : softEdges_) {
            backdrop->addSubview(edge);
        }
        View::performWithoutAnimation([&] {
            backdrop_ = backdrop;
            container->addSubview(backdrop);
            placeArtwork(false);
            backdrop->layoutIfNeeded();
        });
    }
    const auto change = [&] {
        expanded_ = expanded;
        artwork_->setAlpha(expanded ? 0 : 1);
        setNeedsLayout();
        if (const auto view = superview()) {
            view->setNeedsLayout();
            view->layoutIfNeeded();
        }
        layoutIfNeeded();
        placeArtwork(expanded);
        if (expansionHandler_) {
            expansionHandler_(expanded);
        }
    };
    const auto finish = [backdrop = expanded ? nullptr : std::exchange(backdrop_, backdrop_)] {
        if (backdrop) {
            backdrop->removeFromSuperview();
        }
    };
    if (animated && window()) {
        Animation::smooth(0.5).perform(change, [finish](bool) { finish(); });
    } else {
        change();
        finish();
    }
    if (!expanded) {
        // It goes on to its place, and the next one is another view.
        backdrop_.reset();
    }
}

void NowPlayingView::toggleArtwork() {
    setArtworkExpanded(!expanded_);
}

void NowPlayingView::close() {
    slide(0);
}

void NowPlayingView::setClearHandler(std::function<void()> handler) {
    clearHandler_ = std::move(handler);
    pan_->setEnabled(clearHandler_ != nullptr);
}

lightmorph::Size NowPlayingView::sizeThatFits(lightmorph::Size size) const {
    const Metrics &metrics = metricsFor(style_);
    const auto &lines = expanded_ ? metrics.large : metrics.small;
    return {size.width, showsVolume_ ? lines.heightWithVolume : lines.height};
}

std::shared_ptr<View> NowPlayingView::hitTest(lightmorph::Point point) {
    const auto hit = View::hitTest(point);
    // While it is open, the card only closes.
    return hit && offset_ > 0 && !hit->isDescendantOfView(clearGlass_) ? shared_from_this() : hit;
}

void NowPlayingView::layoutSubviews() {
    const auto size = bounds().size;
    const Metrics &metrics = metricsFor(style_);
    const auto &lines = expanded_ ? metrics.large : metrics.small;
    card_->setFrame({-offset_, 0, size.width, size.height});
    const double clear = std::max(0.0, offset_ - clearSpacing);
    clearGlass_->setFrame({size.width - clear, 0, clear, size.height});
    clearGlass_->setAlpha(std::clamp(clear / clearWidth, 0.0, 1.0));
    clearButton_->setFrame({(clear - clearWidth) / 2, 0, clearWidth, size.height});

    artwork_->setFrame(
        {metrics.artworkInset, metrics.artworkInset, metrics.artworkSide, metrics.artworkSide}
    );
    const double waveformX = size.width - metrics.waveformTrailing -
                             (style_ == NowPlayingStyle::Tile ? -textSpacing : WaveformView::size.width);
    placeAt(*waveform_, waveformX + WaveformView::size.width / 2, lines.title + 3, WaveformView::size);
    // Beside the picture, or in the middle and as far from both ends.
    const double left = expanded_ ? size.width - waveformX + textSpacing : metrics.textX;
    const double room = std::max(0.0, waveformX - textSpacing - left);
    const auto placeText = [&](MarqueeLabel &label, double y) {
        const double width = std::min(label.fittingWidth(), room + 2 * MarqueeLabel::fade);
        const double x = expanded_ ? (size.width - width) / 2 : left - MarqueeLabel::fade;
        const double height = label.font().lineHeight();
        label.setFrame({x, y - height / 2, width, height});
    };
    placeText(*title_, lines.title);
    placeText(*artist_, lines.artist);

    const double line = elapsed_->font().lineHeight();
    elapsed_->setFrame({metrics.timeInset, lines.time - line / 2, elapsedWidth_, line});
    remaining_->setFrame(
        {size.width - metrics.timeInset - timeWidth_, lines.time - line / 2, timeWidth_, line}
    );
    const double timelineX = metrics.timeInset + elapsedWidth_ + timeSpacing;
    const double timelineEnd = size.width - metrics.timeInset - timeWidth_ - timeSpacing;
    timeline_->setFrame(
        {timelineX, lines.time - sliderHeight / 2, std::max(0.0, timelineEnd - timelineX), sliderHeight}
    );

    const double middle = size.width / 2;
    const lightmorph::Size button{buttonSide, buttonSide};
    placeAt(*favoriteButton_, metrics.edgeButtonCenter, lines.buttons, button);
    placeAt(*backward_, middle - metrics.trackSpacing, lines.buttons, button);
    placeAt(*playButton_, middle, lines.buttons, button);
    placeAt(*forward_, middle + metrics.trackSpacing, lines.buttons, button);
    placeAt(*routeButton_, size.width - metrics.edgeButtonCenter, lines.buttons, button);

    const double volumeY = lines.buttons + volumeRow;
    const auto quiet = quiet_->sizeThatFits(size);
    const auto loud = loud_->sizeThatFits(size);
    quiet_->setFrame({quietX, volumeY - quiet.height / 2, quiet.width, quiet.height});
    loud_->setFrame(
        {size.width - loudTrailing - loud.width, volumeY - loud.height / 2, loud.width, loud.height}
    );
    volume_->setFrame(
        {volumeLeading,
         volumeY - sliderHeight / 2,
         std::max(0.0, size.width - volumeLeading - volumeTrailing),
         sliderHeight}
    );
    for (const std::shared_ptr<View> &part :
         std::initializer_list<std::shared_ptr<View>>{quiet_, loud_, volume_}) {
        part->setAlpha(showsVolume_ ? 1 : 0);
        part->setUserInteractionEnabled(showsVolume_ && part == volume_);
    }
    if (expanded_) {
        placeArtwork(true);
    }
}

void NowPlayingView::didMoveToWindow() {
    View::didMoveToWindow();
    setNeedsAnimationUpdate();
}

bool NowPlayingView::advanceAnimations(double timestamp) {
    const bool pending = View::advanceAnimations(timestamp);
    if (!player_ || !window()) {
        return pending;
    }
    player_->update();
    update();
    return pending || player_->isPlaying() || player_->isWaiting();
}

void NowPlayingView::update() {
    const double duration = player_ ? player_->duration() : 0;
    const bool live = std::isinf(duration);
    const bool knows = !live && duration > 0;
    playButton_->setSymbol(player_ && player_->isPlaying() ? "pause.fill" : "play.fill");
    playButton_->setEnabled(player_ != nullptr);
    waveform_->setPlaying(player_ && player_->isPlaying() && !player_->isWaiting());
    if (player_ && !volume_->isTracking()) {
        volume_->setValue(player_->isMuted() ? 0 : static_cast<float>(player_->volume()));
    }
    // The player can take a while to arrive where the finger is.
    const double time = !knows                    ? 0
                        : timeline_->isTracking() ? timeline_->value() * duration
                                                  : player_->currentTime();
    const auto setText = [](Label &label, const std::string &text) {
        if (label.text() != text) {
            label.setText(text);
        }
    };
    setText(*elapsed_, live ? "" : timeText(time, duration));
    setText(
        *remaining_, live ? Localization::text("LIVE") : timeText(std::ceil(duration - time), duration, true)
    );
    timeline_->setEnabled(knows);
    if (!timeline_->isTracking()) {
        timeline_->setValue(live ? 1 : knows ? static_cast<float>(time / duration) : 0);
    }
    if (const auto longest = live ? Localization::text("LIVE") : timeText(duration, duration, true);
        longest != longestTime_) {
        longestTime_ = longest;
        timeWidth_ = detail::player::widestTime(*remaining_, longest);
        // A locked phone has the timeline in the middle, and the island beside each time.
        elapsedWidth_ = style_ == NowPlayingStyle::Island && !live
                            ? detail::player::widestTime(*elapsed_, timeText(duration, duration))
                            : timeWidth_;
        setNeedsLayout();
    }
}

void NowPlayingView::presentRoutes() {
    const auto controller = viewControllerForAncestor();
    if (controller && routePicker_ && !controller->presentedViewController()) {
        routePicker_->setSourceView(routeButton_);
        routePicker_->setNowPlaying(artwork_->image(), title_->text(), artist_->text());
        routePicker_->setPlaying(player_ && player_->isPlaying());
        controller->present(routePicker_, true);
    }
}

void NowPlayingView::panned(PanGestureRecognizer &recognizer) {
    const auto self = shared_from_this();
    const double moved = -recognizer.translationInView(self).value_or(lightmorph::Point{}).x;
    switch (recognizer.state()) {
        case GestureState::Began:
            panStart_ = offset_;
            [[fallthrough]];
        case GestureState::Changed: {
            const double offset = std::max(0.0, panStart_ + moved);
            // Past the button it follows the finger with resistance.
            offset_ = offset > openOffset ? openOffset + (offset - openOffset) / 3 : offset;
            clearGlass_->setHidden(false);
            setNeedsLayout();
            break;
        }
        case GestureState::Ended:
        case GestureState::Cancelled: {
            const double velocity = -recognizer.velocityInView(self).value_or(lightmorph::Point{}).x;
            slide(offset_ + velocity * 0.15 > openOffset / 2 ? openOffset : 0);
            break;
        }
        default:
            break;
    }
}

void NowPlayingView::slide(double offset) {
    closeTap_->setEnabled(offset > 0);
    const std::weak_ptr<NowPlayingView> weak = std::static_pointer_cast<NowPlayingView>(shared_from_this());
    // The spring of the list it is in, on a locked phone.
    Animation::smooth(0.531, 0.155)
        .perform(
            [&] {
                offset_ = offset;
                setNeedsLayout();
                layoutIfNeeded();
            },
            [weak](bool) {
                if (const auto view = weak.lock(); view && view->offset_ == 0) {
                    view->clearGlass_->setHidden(true);
                }
            }
        );
}

void NowPlayingView::clear() {
    setUserInteractionEnabled(false);
    setArtworkExpanded(false);
    const std::weak_ptr<NowPlayingView> weak = std::static_pointer_cast<NowPlayingView>(shared_from_this());
    Animation::smooth(0.35).perform(
        [&] {
            setAlpha(0);
            setTransform(lightmorph::Transform3D::scale(0.9, 0.9));
        },
        [weak](bool) {
            const auto view = weak.lock();
            if (!view) {
                return;
            }
            // Out of sight, and as it was for the next song.
            view->setHidden(true);
            view->setAlpha(1);
            view->setTransform({});
            view->setUserInteractionEnabled(true);
            view->offset_ = 0;
            view->closeTap_->setEnabled(false);
            view->clearGlass_->setHidden(true);
            view->setNeedsLayout();
            if (const auto handler = view->clearHandler_) {
                handler();
            }
        }
    );
}
} // namespace morphglass
