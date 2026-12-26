//
//  Created by niihuel on 2026/12/24.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Controllers/RoutePickerController/RoutePickerController.h"
#include "Scene/BackdropLayer.h"
#include "Scene/BlurFilter.h"
#include "Scene/ColorMatrix.h"
#include "Scene/GradientLayer.h"
#include "Scene/ImageContent.h"
#include "Scene/ShapeLayer.h"
#include "Scene/VariableBlurFilter.h"
#include "Source/Menus/ContextMenu/Internal/SymbolFallback.h"
#include "Source/Views/ScrollView/Internal/ScrollEdgeEffectView.h"
#include "Source/Views/ScrollView/Internal/ScrollPocketMaskImage.h"
#include "Morphglass/Animation/Spring.h"
#include "Morphglass/Animation/SpringState.h"
#include "Morphglass/Animation/ViewAnimation/ViewAnimation.h"
#include "Morphglass/Colors/Color.h"
#include "Morphglass/Controllers/Presentation/PresentationController.h"
#include "Morphglass/Controllers/Transition/AnimatedTransitioning.h"
#include "Morphglass/Controllers/Transition/TransitionContext.h"
#include "Morphglass/Controllers/Transition/TransitioningDelegate.h"
#include "Morphglass/Events/Touch.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/VibrancyEffect.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace morphglass {
namespace detail::routePicker {
namespace {
constexpr lightmorph::Size cardSize{348, 320};
constexpr double cardCornerRadius = 36;
constexpr double minimumMargin = 16;

constexpr double headerInset = 20;
constexpr double artworkSide = 64;
constexpr double artworkCornerRadius = 8;
constexpr double headerSpacing = 12;
constexpr double titleCenterY = 43;
constexpr double artistCenterY = 61;
constexpr double waveformTrailing = 30.4;
constexpr double waveformSpacing = 9.6;

// A title that does not fit rests, then scrolls until its next copy takes its place.
constexpr double marqueeDelay = 3;
constexpr double marqueeSpeed = 30;
constexpr double marqueeGap = 40;
// The title fades out over this length at both ends, outside its resting place at the leading one.
constexpr double marqueeFade = 4;

constexpr double rowInset = 16;
constexpr double rowHeight = 48;
constexpr double rowSpacing = 8;
constexpr double rowIconCenterX = 28;
constexpr lightmorph::Size rowIconSize{23, 20.7};
constexpr double rowTextX = 48;
constexpr double rowCheckmarkTrailing = 26;
constexpr lightmorph::Size rowCheckmarkSize{24, 24};
// From the row's end to the speaker's start, which is the checkmark's.
constexpr double rowVolumeTrailing = 36;
// Center lines of the name and the battery in a row that shows both.
constexpr double rowNameCenterY = 17;
constexpr double rowBatteryCenterY = 34;
constexpr lightmorph::Size batterySize{14, 7.5};
constexpr double volumeDragSlop = 4;

// The soft scroll edge effect's reach: outputs fade out under the header and at the card's bottom.
constexpr double edgeFadeHeight = 44;

// How far the blur reaches out of the card, and its radius at the card's edge.
constexpr double blurExtent = 88;
constexpr double blurRadius = 4.4;

// The card springs up from under the container's bottom edge, scaling around a point below it, and closes in
// place while its content blurs out. The blur around it only fades.
constexpr double openingDuration = 0.7;
constexpr double openingResponse = 0.48;
constexpr double openingDampingRatio = 0.72;
constexpr double openingScale = 0.3;
constexpr double anchorDistance = 380;
constexpr double openingBlurFade = 0.21;
constexpr double closingDuration = 0.25;
constexpr double closingScale = 1.055;
constexpr double closingContentBlur = 8;
constexpr double closingContentBlurDuration = 0.1;
constexpr double closingBlurFade = 0.17;

lightmorph::Rect centeredRect(double centerX, double centerY, lightmorph::Size size) {
    return {centerX - size.width / 2, centerY - size.height / 2, size.width, size.height};
}

// A line of `label`'s text centered on `centerY`.
void layoutLine(auto &label, double x, double centerY, double width) {
    label.setFrame(
        {x, centerY - label.font().lineHeight() / 2, std::max(0.0, width), label.font().lineHeight()}
    );
}

// The line of the speaker, which is drawn here as the symbol catalog has none for each volume.
constexpr double glyphLineWidth = 1.85;

void setStroke(lightmorph::ShapeLayer &shape, double width) {
    shape.setFillColor({0, 0, 0, 1});
    shape.setStrokeColor({0, 0, 0, 1});
    shape.setStroke(
        lightmorph::path::StrokeStyle{
            width, lightmorph::path::LineJoin::Round, lightmorph::path::LineCap::Round
        }
    );
}

// Draws a view's content as what lies behind it, with its luminance and chroma scaled and the appearance's
// bias added: over the glass, the outputs lighten without washing out its colors.
void setVibrancy(View &view, float luminance, float chroma, float lightBias, float darkBias) {
    const auto configuration = [&](float bias) {
        VibrantColorMatrixConfiguration result;
        result.colorMatrix = lightmorph::concat(
            {luminance, 0, 0, 0, bias, 0, luminance, 0, 0, bias, 0, 0, luminance, 0, bias, 0, 0, 0, 1, 0},
            lightmorph::ColorMatrix::saturation(chroma / luminance)
        );
        return result;
    };
    view.setContentEffects(
        {VibrancyEffect::vibrantEffect(configuration(lightBias), configuration(darkBias), 1)}
    );
}

// The variable blur's mask: opaque over the card's rounded rect, easing to clear `blurExtent` outside it.
class BlurMaskImageSource final : public lightmorph::ImageSource {
    public:
    explicit BlurMaskImageSource(lightmorph::Size card) : card_(card) {}

    lightmorph::Size pixelSize() const override {
        // The ramp is smooth enough for a quarter of a pixel per point.
        return {
            std::ceil((card_.width + 2 * blurExtent) / 4), std::ceil((card_.height + 2 * blurExtent) / 4)
        };
    }

    bool
    rasterize(size_t width, size_t height, lightmorph::Size, std::vector<uint8_t> &pixels) const override {
        pixels.resize(width * height * 4);
        const double halfWidth = card_.width / 2 + blurExtent;
        const double halfHeight = card_.height / 2 + blurExtent;
        for (size_t row = 0; row < height; ++row) {
            for (size_t column = 0; column < width; ++column) {
                const double x = std::abs((column + 0.5) / width * 2 - 1) * halfWidth;
                const double y = std::abs((row + 0.5) / height * 2 - 1) * halfHeight;
                const double dx = std::max(0.0, x - (card_.width / 2 - cardCornerRadius));
                const double dy = std::max(0.0, y - (card_.height / 2 - cardCornerRadius));
                const double distance = std::hypot(dx, dy) - cardCornerRadius;
                const double alpha =
                    1 -
                    pocketMaskImageEasing(static_cast<float>(std::clamp(distance / blurExtent, 0.0, 1.0)));
                std::fill_n(
                    pixels.data() + (row * width + column) * 4,
                    4,
                    static_cast<uint8_t>(std::lround(std::clamp(alpha, 0.0, 1.0) * 255))
                );
            }
        }
        return true;
    }

    private:
    lightmorph::Size card_;
};
} // namespace

// Bars that rise and fall while the item plays, and rest as dots otherwise. The symbol catalog's waveform is
// a still image.
class WaveformView final : public View {
    public:
    static constexpr lightmorph::Size size{20, 20};

    WaveformView() {
        setUserInteractionEnabled(false);
    }

    void install() {
        for (auto &bar : bars_) {
            bar = std::make_shared<View>();
            bar->setBackgroundColor(Color::white());
            bar->layer()->setCornerRadius(barWidth / 2);
            addSubview(bar);
        }
    }

    void setPlaying(bool playing) {
        playing_ = playing;
        setNeedsAnimationUpdate();
    }

    protected:
    void didMoveToWindow() override {
        View::didMoveToWindow();
        // The material the glass gives the artist's name.
        if (const auto material = Color::secondaryLabel().resolvedMaterial(traitCollection())) {
            setContentEffects({*material});
        }
        setNeedsAnimationUpdate();
    }

    bool advanceAnimations(double timestamp) override {
        const bool pending = View::advanceAnimations(timestamp);
        static constexpr std::array<double, barCount> lows{0.05, 0.07, 0.3, 0.12, 0.09, 0.06};
        static constexpr std::array<double, barCount> highs{0.6, 0.55, 0.85, 0.95, 0.76, 0.5};
        static constexpr std::array<double, barCount> speeds{2.3, 2.7, 7.4, 8.3, 9.1, 9.7};
        for (size_t index = 0; index < bars_.size(); ++index) {
            const double angle = timestamp * speeds[index] + index * 1.7;
            const double wave = 0.5 + 0.3 * std::sin(angle) + 0.2 * std::sin(angle * 1.7);
            const double height =
                playing_ ? std::max(barWidth, size.height * std::lerp(lows[index], highs[index], wave))
                         : barWidth;
            const double x = barWidth / 2 + index * (size.width - barWidth) / (barCount - 1);
            View::performWithoutAnimation([&] {
                bars_[index]->setFrame(centeredRect(x, size.height / 2, {barWidth, height}));
            });
        }
        return pending || (playing_ && window());
    }

    private:
    static constexpr size_t barCount = 6;
    static constexpr double barWidth = 2;
    std::array<std::shared_ptr<View>, barCount> bars_;
    bool playing_ = false;
};

// A line of text that scrolls in a loop while it does not fit.
class MarqueeLabel final : public View {
    public:
    explicit MarqueeLabel(const Font &font) {
        setUserInteractionEnabled(false);
        setClipsToBounds(true);
        for (auto &label : labels_) {
            label = std::make_shared<Label>();
            label->setFont(font);
            label->setTextColor(Color::label());
        }
        fade_->setStartPoint({0, 0.5});
        fade_->setEndPoint({1, 0.5});
        fade_->setColors({{0, 0, 0, 0}, {0, 0, 0, 1}, {0, 0, 0, 1}, {0, 0, 0, 0}});
        layer()->setMask(fade_);
    }

    void install() {
        for (const auto &label : labels_) {
            addSubview(label);
        }
    }

    const Font &font() const {
        return labels_[0]->font();
    }

    void setText(const std::string &text) {
        if (text == labels_[0]->text()) {
            return;
        }
        for (const auto &label : labels_) {
            label->setText(text);
        }
        start_.reset();
        setNeedsLayout();
    }

    protected:
    void didMoveToWindow() override {
        View::didMoveToWindow();
        start_.reset();
        setNeedsAnimationUpdate();
    }

    void layoutSubviews() override {
        const auto size = bounds().size;
        fade_->setFrame({0, 0, size.width, size.height});
        const double fade = std::min(0.5, marqueeFade / size.width);
        fade_->setLocations(std::vector<double>{0, fade, 1 - fade, 1});
        textWidth_ = std::ceil(labels_[0]->intrinsicContentSize().width);
        // The next copy would show beside a title that leaves room for it.
        labels_[1]->setHidden(!scrolls());
        place(0);
        setNeedsAnimationUpdate();
    }

    bool advanceAnimations(double timestamp) override {
        const bool pending = View::advanceAnimations(timestamp);
        if (!window() || !scrolls()) {
            return pending;
        }
        const double elapsed = timestamp - start_.value_or(timestamp);
        start_ = timestamp - elapsed;
        const double cycle = marqueeDelay + (textWidth_ + marqueeGap) / marqueeSpeed;
        place(std::max(0.0, std::fmod(elapsed, cycle) - marqueeDelay) * marqueeSpeed);
        return true;
    }

    private:
    bool scrolls() const {
        return textWidth_ > bounds().size.width - 2 * marqueeFade;
    }

    void place(double offset) {
        View::performWithoutAnimation([&] {
            const double height = bounds().size.height;
            const double x = marqueeFade - offset;
            labels_[0]->setFrame({x, 0, textWidth_, height});
            labels_[1]->setFrame({x + textWidth_ + marqueeGap, 0, textWidth_, height});
        });
    }

    std::array<std::shared_ptr<Label>, 2> labels_;
    std::shared_ptr<lightmorph::GradientLayer> fade_ = std::make_shared<lightmorph::GradientLayer>();
    double textWidth_ = 0;
    std::optional<double> start_;
};

// A speaker with a wave for each third of the volume, crossed out at zero.
class VolumeView final : public View {
    public:
    static constexpr lightmorph::Size size{33, 19.7};

    VolumeView() {
        parts_.fill(SpringState(0, Spring::fromResponse(0.25, 1)));
        lightmorph::Path body;
        body.moveToPoint({2.7, 7});
        for (const lightmorph::path::Vec2 point :
             {lightmorph::path::Vec2{5.9, 7}, {12.6, 2.5}, {12.6, 17.2}, {5.9, 12.7}, {2.7, 12.7}}) {
            body.addLineToPoint(point);
        }
        body.closeSubpath();
        body_->setPath(body.data());
        // The outline rounds the corners.
        setStroke(*body_, 1);
        layer()->addSublayer(body_);
        cut_->setFillRule(lightmorph::path::FillRule::EvenOdd);
        for (size_t index = 0; index < waves_.size(); ++index) {
            static constexpr std::array<std::array<double, 3>, 3> shapes{
                {{17.1, 3.9, 19.5}, {22, 6.6, 25.7}, {26.5, 8.9, 32.4}}
            };
            const auto [x, reach, control] = shapes[index];
            lightmorph::Path wave;
            wave.moveToPoint({x, size.height / 2 - reach});
            wave.addQuadCurveToPoint({x, size.height / 2 + reach}, {control, size.height / 2});
            waves_[index] = std::make_shared<lightmorph::ShapeLayer>();
            waves_[index]->setPath(wave.data());
            waves_[index]->setFills(false);
            setStroke(*waves_[index], glyphLineWidth);
            layer()->addSublayer(waves_[index]);
        }
        slash_->setFills(false);
        setStroke(*slash_, glyphLineWidth);
        layer()->addSublayer(slash_);
        update();
    }

    // Draws the waves or the slash anew.
    void restart() {
        for (auto &part : parts_) {
            part.snap(0);
        }
        update();
    }

    void setVolume(double volume) {
        for (size_t index = 0; index < waves_.size(); ++index) {
            parts_[index].setTarget(volume > index / 3.0 ? 1 : 0);
        }
        parts_.back().setTarget(volume > 0 ? 0 : 1);
        setNeedsAnimationUpdate();
    }

    protected:
    bool advanceAnimations(double timestamp) override {
        const bool pending = View::advanceAnimations(timestamp);
        const double elapsed = timestamp - timestamp_.value_or(timestamp);
        bool moving = false;
        for (auto &part : parts_) {
            moving = part.advance(elapsed) || moving;
        }
        timestamp_ = moving ? std::optional(timestamp) : std::nullopt;
        update();
        return pending || moving;
    }

    private:
    void update() {
        // The outer waves push the speaker aside.
        const lightmorph::Rect frame{
            -1.5 * (parts_[1].value() + parts_[2].value()), 0, size.width, size.height
        };
        body_->setFrame(frame);
        for (size_t index = 0; index < waves_.size(); ++index) {
            waves_[index]->setFrame(frame);
            waves_[index]->setOpacity(std::clamp(parts_[index].value(), 0.0, 1.0));
        }
        const double progress = std::clamp(parts_.back().value(), 0.0, 1.0);
        // Its round end would show as a dot.
        slash_->setOpacity(std::min(1.0, progress * 20));
        body_->setMask(progress > 0 ? cut_ : nullptr);
        if (progress == 0) {
            return;
        }
        const lightmorph::path::Vec2 start{1.3, 2};
        const lightmorph::path::Vec2 direction{18.8, 15.3};
        const lightmorph::path::Vec2 end{start.x + direction.x * progress, start.y + direction.y * progress};
        lightmorph::Path slash;
        slash.moveToPoint(start);
        slash.addLineToPoint(end);
        slash_->setFrame(frame);
        slash_->setPath(slash.data());
        // The slash clears a band of the speaker, wider than itself.
        const double scale = (glyphLineWidth / 2 + 1.4) / std::hypot(direction.x, direction.y);
        const lightmorph::path::Vec2 side{-direction.y * scale, direction.x * scale};
        auto cut = lightmorph::Path::rectangle({0, 0, size.width, size.height});
        cut.moveToPoint(start + side);
        cut.addLineToPoint(end + side);
        cut.addLineToPoint(end - side);
        cut.addLineToPoint(start - side);
        cut.closeSubpath();
        cut_->setFrame({0, 0, size.width, size.height});
        cut_->setPath(cut.data());
    }

    std::shared_ptr<lightmorph::ShapeLayer> body_ = std::make_shared<lightmorph::ShapeLayer>();
    std::shared_ptr<lightmorph::ShapeLayer> cut_ = std::make_shared<lightmorph::ShapeLayer>();
    std::shared_ptr<lightmorph::ShapeLayer> slash_ = std::make_shared<lightmorph::ShapeLayer>();
    std::array<std::shared_ptr<lightmorph::ShapeLayer>, 3> waves_;
    // How far each wave, and then the slash, has appeared.
    std::array<SpringState, 4> parts_;
    std::optional<double> timestamp_;
};

// An output: a capsule with its icon, name and battery. The selected one fills up to its volume, which a
// horizontal drag changes.
class RouteRow final : public Control {
    public:
    // The output's place in the list, which a new list can change.
    size_t index = 0;
    std::function<void(size_t index)> chosen;
    std::function<void(size_t index, double volume)> volumeChanged;

    RouteRow() {
        layer()->setCornerRadius(rowHeight / 2);
        setClipsToBounds(true);
        fade_->setColors({{0, 0, 0, 0}, {0, 0, 0, 1}, {0, 0, 0, 1}, {0, 0, 0, 0}});
        fade_->setInterpolations(std::vector<lightmorph::GradientInterpolation>(3, {0.42, 0, 0.58, 1}));
        for (auto *view : {&track_, &fill_, &draggedFill_}) {
            *view = std::make_shared<View>();
            (*view)->setBackgroundColor(Color::white());
        }
        // Light glass is almost white, so its track darkens to set off the fill.
        setVibrancy(*track_, 0.63f, 1.13f, 0.1f, 0.357f);
        setVibrancy(*fill_, 0.27f, 0.97f, 0.735f, 0.735f);
        draggedFill_->setAlpha(0);
        icon_ = std::make_shared<ImageView>();
        icon_->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
        name_ = std::make_shared<Label>();
        name_->setFont(Font::preferredFont(FontTextStyle::Body).withWeight(FontWeight::Medium));
        checkmark_ = makeCheckmark();
        accessory_ = std::make_shared<View>();
        volumeView_ = std::make_shared<VolumeView>();
        // Unlike the checkmark, the speaker darkens what lies behind it.
        setVibrancy(*volumeView_, 1, 1, -0.51f, -0.51f);
        volumeView_->setAlpha(0);
    }

    // Subviews are added once the view is owned by a shared pointer.
    void install() {
        addSubview(track_);
        addSubview(fill_);
        addSubview(draggedFill_);
        addSubview(icon_);
        addSubview(name_);
        accessory_->addSubview(checkmark_);
        accessory_->addSubview(volumeView_);
        addSubview(accessory_);
        for (const auto &view : subviews()) {
            view->setUserInteractionEnabled(false);
        }
        addAction(
            [this](auto) {
                if (!isSelected() && chosen) {
                    chosen(index);
                }
            },
            ControlEvent::TouchUpInside
        );
    }

    // Shows the output, which can change while a finger is on the row.
    void setRoute(const AudioRoute &route) {
        volume_ = std::clamp(route.volume, 0.0, 1.0);
        icon_->setImage(
            route.image ? route.image->withRenderingMode(ImageRenderingMode::AlwaysTemplate) : nullptr
        );
        name_->setText(route.name);
        batteryLevel_ = route.batteryLevel;
        if (batteryLevel_) {
            if (!battery_) {
                installBattery();
            }
            batteryLevel_ = std::clamp(*batteryLevel_, 0.0, 1.0);
            percentage_->setText(std::to_string(std::lround(*batteryLevel_ * 100)) + "%");
        }
        if (battery_) {
            battery_->setHidden(!batteryLevel_);
        }
        setNeedsLayout();
        updateStyle();
    }

    const std::string &name() const {
        return name_->text();
    }

    double volume() const {
        return volume_;
    }

    bool isDragging() const {
        return dragging_;
    }

    // Fades the output out from the second and third `locations` to the ends of `area`, in its coordinates.
    void setFade(lightmorph::Rect area, std::vector<double> locations) {
        fade_->setFrame(area);
        fade_->setLocations(std::move(locations));
        layer()->setMask(fade_);
    }

    protected:
    void layoutSubviews() override {
        const auto size = bounds().size;
        track_->setFrame({0, 0, size.width, size.height});
        layoutFill();
        icon_->setFrame(centeredRect(rowIconCenterX, size.height / 2, rowIconSize));
        const double textWidth = size.width - rowTextX - 2 * rowCheckmarkTrailing;
        layoutLine(*name_, rowTextX, batteryLevel_ ? rowNameCenterY : size.height / 2, textWidth);
        if (batteryLevel_) {
            battery_->setFrame({0, 0, size.width, size.height});
            const double top = rowBatteryCenterY - batterySize.height / 2;
            batteryBody_->setFrame({rowTextX, top, batterySize.width, batterySize.height});
            batteryCharge_->setFrame({0, 0, batterySize.width * *batteryLevel_, batterySize.height});
            const double terminalX = rowTextX + batterySize.width + 0.8;
            batteryTerminal_->setFrame({terminalX, rowBatteryCenterY - 1.25, 1.4, 2.5});
            const double percentageX = terminalX + 5;
            layoutLine(*percentage_, percentageX, rowBatteryCenterY, textWidth + rowTextX - percentageX);
        }
        accessory_->setFrame({0, 0, size.width, size.height});
        checkmark_->setFrame(
            centeredRect(size.width - rowCheckmarkTrailing, size.height / 2, rowCheckmarkSize)
        );
        volumeView_->setFrame(
            {size.width - rowVolumeTrailing,
             (size.height - VolumeView::size.height) / 2,
             VolumeView::size.width,
             VolumeView::size.height}
        );
    }

    void stateDidChange() override {
        Control::stateDidChange();
        // Only the selected output's volume follows the finger, also when another one becomes it.
        if (!isSelected()) {
            setDragging(false);
        }
        updateStyle();
    }

    bool beginTracking(const std::shared_ptr<Touch> &touch, const Event &event) override {
        // In the list, as a new one can move the row under the finger.
        dragOrigin_ = touch->locationInView(superview()).value_or(lightmorph::Point{});
        return Control::beginTracking(touch, event);
    }

    bool continueTracking(const std::shared_ptr<Touch> &touch, const Event &event) override {
        const auto location = touch->locationInView(superview());
        if (isSelected() && location && bounds().size.width > 0) {
            const double distance = std::abs(location->x - dragOrigin_.x);
            if (!dragging_ && distance > volumeDragSlop && distance > std::abs(location->y - dragOrigin_.y)) {
                // The volume moves from here, without jumping over the slop.
                dragOrigin_ = *location;
                dragVolume_ = volume_;
                volumeView_->restart();
                volumeView_->setVolume(volume_);
                setDragging(true);
            }
            if (dragging_) {
                // shortcut: the volume grows rightwards in right-to-left layouts too, mirror it with the
                // icon and text when the picker supports them.
                const double volume =
                    std::clamp(dragVolume_ + (location->x - dragOrigin_.x) / bounds().size.width, 0.0, 1.0);
                if (volume != volume_) {
                    volume_ = volume;
                    layoutFill();
                    volumeView_->setVolume(volume);
                    if (volumeChanged) {
                        volumeChanged(index, volume);
                    }
                }
            }
        }
        return Control::continueTracking(touch, event);
    }

    void endTracking(const std::shared_ptr<Touch> &touch, const Event &event) override {
        setDragging(false);
        Control::endTracking(touch, event);
    }

    void cancelTracking(const Event *event) override {
        setDragging(false);
        Control::cancelTracking(event);
    }

    // As over a slider, a horizontal drag of the selected output is the volume's: neither a scroll nor a
    // navigation swipe takes it.
    bool gestureRecognizerShouldBegin(const GestureRecognizer &gestureRecognizer) override {
        if (dragging_) {
            return false;
        }
        const auto *pan = dynamic_cast<const PanGestureRecognizer *>(&gestureRecognizer);
        if (isSelected() && pan && gestureRecognizer.isGestureType(GestureType::Pan) &&
            pan->minimumNumberOfTouches() <= 1) {
            const auto movement = pan->translationInView(shared_from_this()).value_or(lightmorph::Point{});
            if (std::abs(movement.x) > std::abs(movement.y)) {
                return false;
            }
        }
        return Control::gestureRecognizerShouldBegin(gestureRecognizer);
    }

    private:
    void installBattery() {
        battery_ = std::make_shared<View>();
        battery_->setUserInteractionEnabled(false);
        percentage_ = std::make_shared<Label>();
        percentage_->setFont(Font::preferredFont(FontTextStyle::Caption1).withWeight(FontWeight::Medium));
        for (auto *part : {&batteryBody_, &batteryCharge_, &batteryTerminal_}) {
            *part = std::make_shared<View>();
        }
        batteryBody_->layer()->setCornerRadius(2.3);
        batteryBody_->setClipsToBounds(true);
        batteryTerminal_->layer()->setCornerRadius(0.7);
        batteryBody_->addSubview(batteryCharge_);
        battery_->addSubview(batteryBody_);
        battery_->addSubview(batteryTerminal_);
        battery_->addSubview(percentage_);
        addSubview(battery_);
    }

    static std::shared_ptr<View> makeCheckmark() {
        const double size = Font::preferredFont(FontTextStyle::Body).pointSize();
        const auto configuration = ImageSymbolConfiguration::withPointSize(size, ImageSymbolWeight::Medium);
        if (const auto symbol = Image::systemNamed("checkmark", configuration)) {
            auto view = std::make_shared<ImageView>(symbol);
            view->setContentGravity(lightmorph::ContentGravity::Center);
            view->setTintColor(selectedContentColor());
            return view;
        }
        // Without system resources the symbol is drawn as text, as menus do.
        auto label = std::make_shared<Label>();
        label->setFont(Font::systemFont(size, FontWeight::Medium));
        label->setText(std::string(contextMenu::symbolFallbackText("checkmark")));
        label->setTextAlignment(TextAlignment::Center);
        label->setTextColor(selectedContentColor());
        return label;
    }

    // The selected capsule is light in both appearances.
    static Color selectedContentColor() {
        return Color::black().withAlphaComponent(0.91f);
    }

    void layoutFill() {
        for (const auto &fill : {fill_, draggedFill_}) {
            fill->setFrame({0, 0, bounds().size.width * volume_, bounds().size.height});
        }
    }

    // While its volume changes the output fills with plain white, and a speaker stands in for the checkmark.
    void setDragging(bool dragging) {
        if (dragging_ == dragging) {
            return;
        }
        dragging_ = dragging;
        const std::shared_ptr<View> speaker = volumeView_;
        View::animate(0.1, [&] {
            draggedFill_->setAlpha(dragging ? 1 : 0);
            (dragging ? checkmark_ : speaker)->setAlpha(0);
        });
        View::animate(0.15, 0.1, {}, [&] { (dragging ? speaker : checkmark_)->setAlpha(1); });
    }

    void updateStyle() {
        const bool selected = isSelected();
        setBackgroundColor(
            Color::label().withAlphaComponent(selected ? 0 : (isHighlighted() ? 0.15f : 0.07f))
        );
        track_->setAlpha(selected ? 1 : 0);
        fill_->setAlpha(selected ? 1 : 0);
        accessory_->setAlpha(selected ? 1 : 0);
        const Color content = selected ? selectedContentColor() : Color::label();
        icon_->setTintColor(content);
        name_->setTextColor(content);
        if (batteryLevel_) {
            percentage_->setTextColor(content);
            batteryBody_->setBackgroundColor(content.withAlphaComponent(0.4f));
            batteryCharge_->setBackgroundColor(content);
            batteryTerminal_->setBackgroundColor(content);
        }
    }

    std::shared_ptr<lightmorph::GradientLayer> fade_ = std::make_shared<lightmorph::GradientLayer>();
    double volume_ = 0;
    std::optional<double> batteryLevel_;
    bool dragging_ = false;
    lightmorph::Point dragOrigin_;
    double dragVolume_ = 0;
    std::shared_ptr<View> track_;
    std::shared_ptr<View> fill_;
    // Plain white, shown while the volume changes.
    std::shared_ptr<View> draggedFill_;
    std::shared_ptr<ImageView> icon_;
    std::shared_ptr<Label> name_;
    // Created with the output's first battery level.
    std::shared_ptr<View> battery_;
    std::shared_ptr<Label> percentage_;
    std::shared_ptr<View> batteryBody_;
    std::shared_ptr<View> batteryCharge_;
    std::shared_ptr<View> batteryTerminal_;
    std::shared_ptr<View> accessory_;
    std::shared_ptr<View> checkmark_;
    std::shared_ptr<VolumeView> volumeView_;
};

// The glass card with the playing item and the outputs.
class RoutePickerView final : public View, public ScrollViewDelegate {
    public:
    explicit RoutePickerView(std::weak_ptr<RoutePickerController> controller)
        : controller_(std::move(controller)) {
        layer()->setName("RoutePickerView");
        glass_ = std::make_shared<VisualEffectView>(makeGlass(interactive_));
        glass_->setContinuousCornerRadius(cardCornerRadius);
        content_ = std::make_shared<View>();
        artwork_ = std::make_shared<ImageView>();
        artwork_->setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
        artwork_->setBackgroundColor(Color::label().withAlphaComponent(0.12f));
        artwork_->layer()->setCornerRadius(artworkCornerRadius);
        artwork_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        artwork_->setClipsToBounds(true);
        // The artwork clips its image, and would clip its shadow.
        artworkShadow_ = std::make_shared<View>();
        artworkShadow_->layer()->setCornerRadius(artworkCornerRadius);
        artworkShadow_->layer()->setShadowPathIsBounds(true);
        artworkShadow_->layer()->setShadowColor(lightmorph::Color{0, 0, 0, 1});
        artworkShadow_->layer()->setShadowOffset({0, 3});
        artworkShadow_->layer()->setShadowRadius(5);
        artworkShadow_->layer()->setShadowOpacity(0.3f);
        title_ = std::make_shared<MarqueeLabel>(
            Font::preferredFont(FontTextStyle::Subheadline).withWeight(FontWeight::Semibold)
        );
        artist_ = std::make_shared<Label>();
        artist_->setFont(Font::preferredFont(FontTextStyle::Subheadline));
        artist_->setTextColor(Color::secondaryLabel());
        waveform_ = std::make_shared<WaveformView>();
        list_ = std::make_shared<ScrollView>();
        list_->setShowsHorizontalScrollIndicator(false);
        // The card lies in the safe area, but passes over the bottom inset while it opens.
        list_->setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
        // The indicator starts below the edge effect and ends where the card's corner begins.
        list_->setVerticalScrollIndicatorInsets({edgeFadeHeight, 0, cardCornerRadius, 0});
        // The volume follows the finger from the touch.
        list_->setDelaysContentTouches(false);
    }

    void install() {
        addSubview(glass_);
        glass_->contentView()->addSubview(content_);
        content_->addSubview(artworkShadow_);
        content_->addSubview(artwork_);
        content_->addSubview(title_);
        content_->addSubview(artist_);
        content_->addSubview(waveform_);
        title_->install();
        waveform_->install();
        content_->addSubview(list_);
        content_->addSubview(edgeEffect_);
        list_->setDelegate(std::shared_ptr<ScrollViewDelegate>(shared_from_this(), this));
    }

    void scrollViewDidScroll(ScrollView &) override {
        updateEdgeFade();
    }

    void reloadNowPlaying() {
        if (const auto controller = controller_.lock()) {
            artwork_->setImage(controller->artwork_);
            title_->setText(controller->songTitle_);
            artist_->setText(controller->artist_);
            waveform_->setPlaying(controller->playing_);
        }
    }

    void reloadRoutes() {
        const auto controller = controller_.lock();
        if (!controller) {
            return;
        }
        auto &routes = controller->routes_;
        const size_t selectedIndex = controller->selectedIndex_;
        auto previous = std::exchange(rows_, std::vector<std::shared_ptr<RouteRow>>(routes.size()));
        // An output keeps its row, as a finger may be on it.
        // shortcut: outputs are told apart by name, so of several with one name only the selected one is sure
        // to keep its row. Give AudioRoute an identifier when applications list such outputs.
        const auto keepRow = [&](size_t index, bool onlySelected) {
            const auto row = std::ranges::find_if(previous, [&](const auto &row) {
                return row->name() == routes[index].name && (row->isSelected() || !onlySelected);
            });
            if (row != previous.end()) {
                rows_[index] = *row;
                previous.erase(row);
            }
        };
        keepRow(selectedIndex, true);
        for (size_t index = 0; index < routes.size(); ++index) {
            auto &row = rows_[index];
            if (!row) {
                keepRow(index, false);
            }
            if (!row) {
                row = makeRow();
            }
            if (row->isDragging()) {
                // The finger is ahead of the volume the new list was made with.
                routes[index].volume = row->volume();
            }
            row->index = index;
            row->setRoute(routes[index]);
            row->setSelected(index == selectedIndex);
        }
        for (const auto &row : previous) {
            row->removeFromSuperview();
        }
        setNeedsLayout();
    }

    void showSelection(size_t selectedIndex) {
        View::animate(0.25, [this, selectedIndex] {
            for (size_t index = 0; index < rows_.size(); ++index) {
                rows_[index]->setSelected(index == selectedIndex);
            }
        });
    }

    void setContentBlur(double radius) {
        if (radius > 0) {
            blur_->setRadius(radius);
            if (content_->layer()->filters().empty()) {
                content_->layer()->setFilters({blur_});
            }
        } else if (!content_->layer()->filters().empty()) {
            content_->layer()->setFilters({});
        }
    }

    protected:
    void layoutSubviews() override {
        const auto size = bounds().size;
        glass_->setFrame({0, 0, size.width, size.height});
        content_->setFrame({0, 0, size.width, size.height});
        for (const auto &view : {artworkShadow_, std::shared_ptr<View>(artwork_)}) {
            view->setFrame({headerInset, headerInset, artworkSide, artworkSide});
        }
        const double waveformX = size.width - waveformTrailing - WaveformView::size.width;
        waveform_->setFrame(
            {waveformX,
             headerInset + (artworkSide - WaveformView::size.height) / 2,
             WaveformView::size.width,
             WaveformView::size.height}
        );
        const double textX = headerInset + artworkSide + headerSpacing;
        const double textWidth = waveformX - waveformSpacing - textX;
        layoutLine(*title_, textX - marqueeFade, titleCenterY, textWidth + marqueeFade);
        layoutLine(*artist_, textX, artistCenterY, textWidth);
        // The list starts a row's spacing above its first output's resting place, so that outputs fade out
        // clear of the artwork.
        const double listY = 2 * headerInset + artworkSide - rowSpacing;
        const lightmorph::Size listSize{size.width, std::max(0.0, size.height - listY)};
        list_->setFrame({0, listY, listSize.width, listSize.height});
        edgeEffect_->setFrame({0, listY, listSize.width, edgeFadeHeight});
        const auto traits = traitCollection();
        ScrollEdgeEffectConfiguration effect;
        effect.variant = ScrollEdgeEffectVariant::Soft;
        effect.width = listSize.width;
        effect.barHeight = 0;
        effect.fills = false;
        effect.dark = traits.userInterfaceStyle == UserInterfaceStyle::Dark;
        effect.displayScale = traits.displayScale > 0 ? traits.displayScale : 1;
        edgeEffect_->configure(effect, false);
        double y = rowSpacing;
        for (const auto &row : rows_) {
            row->setFrame({rowInset, y, size.width - 2 * rowInset, rowHeight});
            y += rowHeight + rowSpacing;
        }
        list_->setContentSize({size.width, y - rowSpacing + rowInset});
        // shortcut: a card whose outputs scroll does not react to touches, as the renderer draws the edge
        // fades without the glass below them while the card scales. Remove it once masked vibrancy reads the
        // glass at any scale.
        if (const bool interactive = list_->contentSize().height <= listSize.height;
            interactive != interactive_) {
            interactive_ = interactive;
            View::performWithoutAnimation([&] { glass_->setEffect(makeGlass(interactive)); });
        }
        updateEdgeFade();
    }

    private:
    std::shared_ptr<RouteRow> makeRow() {
        auto row = std::make_shared<RouteRow>();
        const auto weak = controller_;
        row->chosen = [weak](size_t index) {
            if (const auto controller = weak.lock()) {
                controller->selectRoute(index);
            }
        };
        row->volumeChanged = [weak](size_t index, double volume) {
            if (const auto controller = weak.lock()) {
                controller->changeVolume(index, volume);
            }
        };
        row->install();
        list_->addSubview(row);
        return row;
    }

    static std::shared_ptr<GlassEffect> makeGlass(bool interactive) {
        const auto glass = GlassEffect::effectWithStyle(GlassEffectStyle::Regular);
        glass->setInteractive(interactive);
        return glass;
    }

    // At rest a fade only covers the gap beside the first or last output; it reaches its full height as
    // outputs scroll past that edge.
    void updateEdgeFade() {
        const auto [width, height] = list_->bounds().size;
        if (height < 2 * edgeFadeHeight) {
            return;
        }
        const double above = list_->contentOffset().y;
        const double below = list_->contentSize().height - height - above;
        const double top = std::clamp(rowSpacing + above, rowSpacing, edgeFadeHeight);
        const double bottom = std::clamp(rowInset + below, rowInset, edgeFadeHeight);
        // Over glass the edge effect has no background color to fade the outputs into, so masks fade them.
        // Only the outputs at an edge have one: inside a mask vibrancy misses the glass while the card
        // scales.
        for (const auto &row : rows_) {
            const double y = row->center().y - rowHeight / 2 - above;
            if (y < top || y + rowHeight > height - bottom) {
                row->setFade({-rowInset, -y, width, height}, {0, top / height, 1 - bottom / height, 1});
            } else {
                row->layer()->setMask(nullptr);
            }
        }
        edgeEffect_->setShown(above > 0, true);
    }

    std::weak_ptr<RoutePickerController> controller_;
    std::shared_ptr<VisualEffectView> glass_;
    std::shared_ptr<View> content_;
    std::shared_ptr<View> artworkShadow_;
    std::shared_ptr<ImageView> artwork_;
    std::shared_ptr<MarqueeLabel> title_;
    std::shared_ptr<Label> artist_;
    std::shared_ptr<WaveformView> waveform_;
    std::shared_ptr<ScrollView> list_;
    std::shared_ptr<ScrollEdgeEffectView> edgeEffect_ = std::make_shared<ScrollEdgeEffectView>();
    bool interactive_ = true;
    std::vector<std::shared_ptr<RouteRow>> rows_;
    std::shared_ptr<lightmorph::BlurFilter> blur_ = std::make_shared<lightmorph::BlurFilter>();
};

// Fills the container behind the card: blurs what lies near the card and takes the taps outside it.
class RoutePickerBackdropView final : public View {
    public:
    std::function<void()> tapped;

    RoutePickerBackdropView() {
        layer()->setName("RoutePickerBackdropView");
        // As the scroll edge effect's pocket, the capture is at half resolution.
        backdrop_->setScale(0.5);
        mask_->setCompositesInParent(false);
        backdrop_->addSublayer(mask_);
        blur_->setRadius(blurRadius);
        blur_->setMask(mask_);
        blur_->setNormalizesEdges(true);
        blur_->setFade(true);
        backdrop_->setFilters({blur_});
        layer()->addSublayer(backdrop_);
    }

    void handleTap() {
        if (tapped) {
            tapped();
        }
    }

    void setCardFrame(lightmorph::Rect card) {
        const lightmorph::Size size{card.size.width + 2 * blurExtent, card.size.height + 2 * blurExtent};
        if (backdrop_->bounds().size != size) {
            backdrop_->setBounds({0, 0, size.width, size.height});
            mask_->setBounds({0, 0, size.width, size.height});
            mask_->setPosition({size.width / 2, size.height / 2});
            mask_->setContent(
                std::make_shared<lightmorph::ImageContent>(std::make_shared<BlurMaskImageSource>(card.size))
            );
        }
        backdrop_->setPosition({card.origin.x + card.size.width / 2, card.origin.y + card.size.height / 2});
    }

    void setBlurOpacity(double opacity) {
        backdrop_->setOpacity(opacity);
    }

    private:
    std::shared_ptr<lightmorph::BackdropLayer> backdrop_ = std::make_shared<lightmorph::BackdropLayer>();
    std::shared_ptr<lightmorph::Layer> mask_ = std::make_shared<lightmorph::Layer>();
    std::shared_ptr<lightmorph::VariableBlurFilter> blur_ =
        std::make_shared<lightmorph::VariableBlurFilter>();
};

// The card at the bottom of the container's safe area, centered on the source view; where the width is
// regular, in the middle of the container.
class RoutePickerPresentationController final : public PresentationController {
    public:
    using PresentationController::PresentationController;

    lightmorph::Rect frameOfPresentedViewInContainerView() const override {
        const auto container = containerView();
        if (!container) {
            return {};
        }
        const auto bounds = container->bounds().size;
        const auto safe = container->safeAreaInsets();
        const double left = std::max(minimumMargin, safe.left);
        const double right = std::max(minimumMargin, safe.right);
        const double top = std::max(minimumMargin, safe.top);
        const double bottom = restingMargin();
        const double width = std::clamp(bounds.width - left - right, 0.0, cardSize.width);
        const double height = std::clamp(bounds.height - top - bottom, 0.0, cardSize.height);
        if (centersInContainer()) {
            return {
                (left + bounds.width - right - width) / 2,
                (top + bounds.height - bottom - height) / 2,
                width,
                height
            };
        }
        const double x =
            std::clamp(sourceCenterX() - width / 2, left, std::max(left, bounds.width - right - width));
        return {x, bounds.height - bottom - height, width, height};
    }

    bool shouldRemovePresentersView() const override {
        return false;
    }

    void presentationTransitionWillBegin() override {
        if (!backdrop_) {
            backdrop_ = std::make_shared<RoutePickerBackdropView>();
            const std::weak_ptr<ViewController> presented = presentedViewController();
            backdrop_->tapped = [presented] {
                const auto controller = presented.lock();
                if (controller && !controller->isTransitioning()) {
                    controller->dismiss(true);
                }
            };
            auto tap = std::make_shared<TapGestureRecognizer>();
            tap->addTarget(backdrop_, &RoutePickerBackdropView::handleTap);
            backdrop_->addGestureRecognizer(tap);
        }
        containerView()->insertSubview(backdrop_, 0);
        layoutBackdrop();
        backdrop_->setBlurOpacity(0);
    }

    void presentationTransitionDidEnd(bool completed) override {
        if (completed) {
            apply(1, 1, 0, 1);
        }
    }

    void dismissalTransitionDidEnd(bool completed) override {
        // Leaves the card as it was before it closed, for a later presentation.
        apply(1, 1, 0, completed ? 0 : 1);
        if (completed && backdrop_) {
            backdrop_->removeFromSuperview();
        }
    }

    void containerViewWillLayoutSubviews() override {
        layoutBackdrop();
        const auto view = presentedView();
        if (view && view->superview() == containerView()) {
            const auto transform = view->transform();
            View::performWithoutAnimation([&] {
                view->setTransform({});
                view->setFrame(frameOfPresentedViewInContainerView());
                view->setTransform(transform);
            });
        }
    }

    // Scales the card around its center.
    void apply(double scale, double alpha, double contentBlur, double blurOpacity) {
        apply(lightmorph::Transform3D::scale(scale, scale), alpha, contentBlur, blurOpacity);
    }

    // Scales the card around the source's center line, below the container.
    void applyRise(double scale, double blurOpacity) {
        const auto view = presentedView();
        const auto container = containerView();
        const double anchorX =
            view && container && !centersInContainer() ? sourceCenterX() - view->center().x : 0;
        const double anchorY = view && container ? container->bounds().size.height - view->center().y -
                                                       restingMargin() + anchorDistance
                                                 : 0;
        const auto offset =
            lightmorph::Transform3D::translation(anchorX * (1 - scale), anchorY * (1 - scale));
        apply(lightmorph::Transform3D::scale(scale, scale).concatenated(offset), 1, 0, blurOpacity);
    }

    private:
    bool centersInContainer() const {
        const auto container = containerView();
        return container &&
               container->traitCollection().horizontalSizeClass == UserInterfaceSizeClass::Regular;
    }

    // Between the card at the bottom and the container's edge.
    double restingMargin() const {
        return std::max(minimumMargin, containerView()->safeAreaInsets().bottom);
    }

    void
    apply(const lightmorph::Transform3D &transform, double alpha, double contentBlur, double blurOpacity) {
        const auto view = std::dynamic_pointer_cast<RoutePickerView>(presentedView());
        if (!view) {
            return;
        }
        View::performWithoutAnimation([&] {
            view->setTransform(transform);
            view->setAlpha(alpha);
            view->setContentBlur(contentBlur);
            if (backdrop_) {
                backdrop_->setBlurOpacity(blurOpacity);
            }
        });
    }

    // In the container, whose center stands in for a missing or detached source.
    double sourceCenterX() const {
        const auto container = containerView();
        const auto controller = std::static_pointer_cast<RoutePickerController>(presentedViewController());
        if (const auto source = controller ? controller->sourceView() : nullptr) {
            const auto size = source->bounds().size;
            if (const auto point = source->convertPointToView({size.width / 2, size.height / 2}, container)) {
                return point->x;
            }
        }
        return container->bounds().size.width / 2;
    }

    void layoutBackdrop() {
        const auto container = containerView();
        if (container && backdrop_) {
            View::performWithoutAnimation([&] {
                backdrop_->setFrame(container->bounds());
                backdrop_->setCardFrame(frameOfPresentedViewInContainerView());
            });
        }
    }

    std::shared_ptr<RoutePickerBackdropView> backdrop_;
};

class RoutePickerTransitionAnimator final : public AnimatedTransitioning {
    public:
    explicit RoutePickerTransitionAnimator(bool presenting) : presenting_(presenting) {}

    double transitionDuration(const TransitionContext &) const override {
        return presenting_ ? openingDuration : closingDuration;
    }

    void animateTransition(const std::shared_ptr<TransitionContext> &context) override {
        const auto controller =
            context->viewControllerForKey(presenting_ ? TransitionKey::To : TransitionKey::From);
        const auto presentation = std::dynamic_pointer_cast<RoutePickerPresentationController>(
            controller ? controller->presentationController() : nullptr
        );
        context->animate(
            transitionDuration(*context), [presentation, presenting = presenting_](double progress) {
                if (!presentation) {
                    return;
                }
                const auto ease = [](double fraction) {
                    return ViewAnimation::progress(AnimationCurve::EaseInOut, std::min(1.0, fraction));
                };
                if (presenting) {
                    static const Spring spring = Spring::fromResponse(openingResponse, openingDampingRatio);
                    const double time = progress * openingDuration;
                    const double fraction = progress >= 1 ? 1 : spring.value(1.0, time);
                    presentation->applyRise(
                        std::lerp(openingScale, 1.0, fraction), ease(time / openingBlurFade)
                    );
                } else {
                    const double time = progress * closingDuration;
                    const double fraction = ease(progress);
                    presentation->apply(
                        std::lerp(1.0, closingScale, fraction),
                        1 - fraction,
                        closingContentBlur * std::min(1.0, time / closingContentBlurDuration),
                        1 - std::min(1.0, time / closingBlurFade)
                    );
                }
            }
        );
    }

    private:
    bool presenting_;
};

class RoutePickerTransitioningDelegate final : public TransitioningDelegate {
    public:
    std::shared_ptr<AnimatedTransitioning> animationControllerForPresentedController(
        const std::shared_ptr<ViewController> &,
        const std::shared_ptr<ViewController> &,
        const std::shared_ptr<ViewController> &
    ) override {
        return std::make_shared<RoutePickerTransitionAnimator>(true);
    }

    std::shared_ptr<AnimatedTransitioning>
    animationControllerForDismissedController(const std::shared_ptr<ViewController> &) override {
        return std::make_shared<RoutePickerTransitionAnimator>(false);
    }

    std::shared_ptr<PresentationController> presentationControllerForPresentedController(
        const std::shared_ptr<ViewController> &presented,
        const std::shared_ptr<ViewController> &presenting,
        const std::shared_ptr<ViewController> &
    ) override {
        return std::make_shared<RoutePickerPresentationController>(
            presented, presenting, PresentationStyle::Custom
        );
    }
};
} // namespace detail::routePicker

std::shared_ptr<RoutePickerController>
RoutePickerController::create(std::vector<AudioRoute> routes, size_t selectedIndex) {
    return std::shared_ptr<RoutePickerController>(
        new RoutePickerController(std::move(routes), selectedIndex)
    );
}

RoutePickerController::RoutePickerController(std::vector<AudioRoute> routes, size_t selectedIndex)
    : transitioningDelegate_(std::make_shared<detail::routePicker::RoutePickerTransitioningDelegate>()) {
    setRoutes(std::move(routes), selectedIndex);
    setModalPresentationStyle(PresentationStyle::Custom);
    setTransitioningDelegate(transitioningDelegate_);
}

RoutePickerController::~RoutePickerController() = default;

void RoutePickerController::setRoutes(std::vector<AudioRoute> routes, size_t selectedIndex) {
    if (selectedIndex >= routes.size()) {
        throw std::invalid_argument("The selected route must be one of the picker's routes");
    }
    routes_ = std::move(routes);
    selectedIndex_ = selectedIndex;
    if (pickerView_) {
        pickerView_->reloadRoutes();
    }
}

void RoutePickerController::setNowPlaying(
    std::shared_ptr<const Image> artwork, std::string title, std::string artist
) {
    artwork_ = std::move(artwork);
    songTitle_ = std::move(title);
    artist_ = std::move(artist);
    if (pickerView_) {
        pickerView_->reloadNowPlaying();
    }
}

void RoutePickerController::setPlaying(bool playing) {
    playing_ = playing;
    if (pickerView_) {
        pickerView_->reloadNowPlaying();
    }
}

void RoutePickerController::loadView() {
    pickerView_ = std::make_shared<detail::routePicker::RoutePickerView>(
        std::static_pointer_cast<RoutePickerController>(shared_from_this())
    );
    pickerView_->install();
    pickerView_->reloadNowPlaying();
    pickerView_->reloadRoutes();
    setView(pickerView_);
}

void RoutePickerController::selectRoute(size_t index) {
    selectedIndex_ = index;
    pickerView_->showSelection(index);
    if (selectionHandler_) {
        selectionHandler_(index);
    }
}

void RoutePickerController::changeVolume(size_t index, double volume) {
    routes_[index].volume = volume;
    if (volumeHandler_) {
        volumeHandler_(index, volume);
    }
}
} // namespace morphglass
