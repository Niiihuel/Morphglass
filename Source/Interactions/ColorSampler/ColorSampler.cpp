//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Interactions/ColorSampler/ColorSampler.h"
#include "Scene/BackdropLayer.h"
#include "Morphglass/Animation/ViewAnimation/ViewAnimation.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Application/WindowScene.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/KeyCommand/KeyCommand.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Interactions/PointerInteraction/PointerInteraction.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <stdexcept>
#include <utility>

namespace morphglass {
namespace {
// Measured from NSColorSampler in macOS 27.
constexpr double discDiameter = 120;
constexpr double ringDiameter = 94;
constexpr double lineWidth = 3;
constexpr double cellSide = 11;
constexpr float gridAlpha = 0.6f;
constexpr double targetSide = 14;
constexpr double targetCornerRadius = 3.5;
constexpr float shadowOpacity = 0.9f;
constexpr double shadowRadius = 4.8;
// What is magnified ends beneath the ring.
constexpr double pixelsDiameter = ringDiameter - lineWidth;

constexpr double animationDuration = 0.2;
constexpr double closedScale = 0.5;
// The color of the last place arrives a few frames after it.
constexpr double measuringDelay = 0.1;

lightmorph::Rect centered(double side) {
    return {(discDiameter - side) / 2, (discDiameter - side) / 2, side, side};
}

// A round view, or the edge of one.
std::shared_ptr<View> disc(double diameter) {
    const auto view = std::make_shared<View>();
    view->setFrame(centered(diameter));
    view->layer()->setCornerRadius(diameter / 2);
    return view;
}

std::shared_ptr<ShapeView> edge(double side, double width, Shape shape = Shape::circle()) {
    const auto view = ShapeView::create(std::move(shape), std::nullopt);
    view->setFrame(centered(side));
    view->setStrokeStyle({.lineWidth = width, .isInside = true});
    view->setStroke(Color::white());
    return view;
}

// The disc has the color, around the ring, and the ring has the pixels.
class LoupeView final : public View {
    public:
    std::function<void(lightmorph::Color)> measured;

    LoupeView() {
        layer()->setName("ColorLoupe");
        pixels_->setCornerRadius(pixelsDiameter / 2);
        pixels_->setClipToBounds(true);
        pixels_->setMagnificationFilter(lightmorph::ContentFilter::Nearest);
        pixels_->setTracksLuma(true);
        pixels_->setLumaUpdateRate(0);
        pixels_->setColorMeasuredHandler([this](lightmorph::Color color) {
            disc_->setStroke(Color(color));
            if (measured) {
                measured(color);
            }
        });
        shadow_->layer()->setShadowColor(lightmorph::Color{0, 0, 0, 1});
        shadow_->layer()->setShadowOpacity(shadowOpacity);
        shadow_->layer()->setShadowRadius(shadowRadius);
        shadow_->layer()->setShadowOffset({0, 0});
        shadow_->layer()->setShadowPathIsBounds(true);
        // It is not over the pixels.
        shadow_->layer()->setPunchoutShadow(true);
        disc_->setStroke(std::nullopt);
        grid_->setClipsToBounds(true);
    }

    ~LoupeView() override {
        pixels_->setColorMeasuredHandler(nullptr);
    }

    void install() {
        setUserInteractionEnabled(false);
        setBounds({0, 0, discDiameter, discDiameter});
        layer()->addSublayer(pixels_);
        for (const auto &view : std::initializer_list<std::shared_ptr<View>>{
                 shadow_,
                 disc_,
                 grid_,
                 edge(ringDiameter, lineWidth),
                 edge(targetSide, lineWidth, Shape::roundedRectangle(targetCornerRadius))
             }) {
            addSubview(view);
        }
        for (double place = cellSide / 2; place < pixelsDiameter / 2; place += cellSide) {
            for (const double offset : {-place, place}) {
                const double start = pixelsDiameter / 2 + offset - 0.5;
                for (const lightmorph::Rect &frame :
                     {lightmorph::Rect{start, 0, 1, pixelsDiameter},
                      lightmorph::Rect{0, start, pixelsDiameter, 1}}) {
                    const auto line = std::make_shared<View>();
                    grid_->addSubview(line);
                    line->setFrame(frame);
                    line->setBackgroundColor(Color::withWhite(1, gridAlpha));
                }
            }
        }
    }

    // A cell is a pixel of the screen, and the one in the middle is that of the point.
    void setPixelScale(double scale) {
        const double middle = discDiameter / 2 + 0.5 / scale;
        pixels_->setBounds({0, 0, pixelsDiameter, pixelsDiameter});
        pixels_->setPosition({middle, middle});
        pixels_->setZoom(cellSide * scale);
        const double start = (pixelsDiameter - 1 / scale) / 2;
        pixels_->setLumaSubrect({start, start, 1 / scale, 1 / scale});
    }

    private:
    std::shared_ptr<lightmorph::BackdropLayer> pixels_ = std::make_shared<lightmorph::BackdropLayer>();
    std::shared_ptr<View> shadow_ = disc(discDiameter);
    std::shared_ptr<ShapeView> disc_ = edge(discDiameter, (discDiameter - pixelsDiameter) / 2);
    std::shared_ptr<View> grid_ = disc(pixelsDiameter);
};

class HiddenPointer final : public PointerInteractionDelegate {
    public:
    std::optional<PointerStyle>
    styleForRegion(PointerInteraction &, const std::shared_ptr<PointerRegion> &) override {
        return PointerStyle::hiddenPointerStyle();
    }
};

class SamplerView final : public View {
    public:
    explicit SamplerView(ColorSampler::Handler handler) : handler_(std::move(handler)) {
        layer()->setName("ColorSampler");
    }

    void install(const std::shared_ptr<Window> &window) {
        const auto self = std::static_pointer_cast<SamplerView>(shared_from_this());
        const auto scene = window->windowScene();
        window->addSubview(self);
        setFrame(window->bounds());
        loupe_ = std::make_shared<LoupeView>();
        loupe_->install();
        loupe_->measured = [this](lightmorph::Color color) { color_ = color; };
        addSubview(loupe_);
        moveTo({bounds().size.width / 2, bounds().size.height / 2});

        hover_ = std::make_shared<HoverGestureRecognizer>();
        hover_->addTarget(self, &SamplerView::hovered);
        addGestureRecognizer(hover_);
        addInteraction(std::make_shared<PointerInteraction>(hiddenPointer_));
        window->setKeyCommand(
            this,
            KeyCommand{
                .key = Key::Escape,
                .modifiers = 0,
                .handler =
                    [weak = std::weak_ptr(self)] {
                        if (const auto self = weak.lock()) {
                            self->finish(std::nullopt);
                        }
                    },
                .wantsPriorityOverSystemBehavior = true
            }
        );
        if (scene) {
            // The loupe is in the pointer's place, wherever it rests.
            drewPointer_ = scene->prefersDrawnPointer();
            scene->setPrefersDrawnPointer(true);
            scene->contentDidScroll();
        }
        View::performWithoutAnimation([&] { setOpen(false); });
        View::animate(animationDuration, 0, {}, [&] { setOpen(true); });
    }

    // Everything is its own while it is there.
    bool pointInside(lightmorph::Point) const override {
        return true;
    }

    void touchesBegan(const Touches &touches, const Event &) override {
        if (!touch_.expired() || isFinishing_) {
            return;
        }
        const auto &touch = touches.front();
        touch_ = touch;
        follow(*touch);
    }

    void touchesMoved(const Touches &touches, const Event &) override {
        if (const auto touch = touch_.lock(); touch && std::ranges::count(touches, touch)) {
            follow(*touch);
        }
    }

    void touchesEnded(const Touches &touches, const Event &event) override {
        const auto touch = touch_.lock();
        if (!touch || !std::ranges::count(touches, touch)) {
            return;
        }
        touchesMoved(touches, event);
        touch_.reset();
        isFinishing_ = true;
        timer_ = Timer::create(measuringDelay, false, [this](Timer &) {
            finish(color_ ? std::optional(Color(*color_)) : std::nullopt);
        });
        window()->eventDispatcher()->addTimer(timer_);
    }

    void touchesCancelled(const Touches &, const Event &) override {
        touch_.reset();
    }

    protected:
    void didMoveToWindow() override {
        if (!window()) {
            // Whoever took it away gets no color.
            finish(std::nullopt);
        }
    }

    private:
    // A finger, which covers what is under it, moves the loupe from where it is.
    void follow(const Touch &touch) {
        const auto self = shared_from_this();
        const auto location = touch.locationInView(self);
        const auto previous = touch.previousLocationInView(self);
        if (!location || !previous) {
            return;
        }
        if (touch.type() == TouchType::Touch) {
            moveTo({point_.x + location->x - previous->x, point_.y + location->y - previous->y});
        } else {
            moveTo(*location);
        }
    }

    void hovered() {
        const auto location = hover_->locationInView(shared_from_this());
        if (location && !isFinishing_ &&
            (hover_->state() == GestureState::Began || hover_->state() == GestureState::Changed)) {
            moveTo(*location);
        }
    }

    void moveTo(lightmorph::Point point) {
        const double scale = std::max(1.0, traitCollection().displayScale);
        const auto size = window()->bounds().size;
        point_ = {
            std::clamp(point.x, 0.0, std::max(0.0, size.width - 1 / scale)),
            std::clamp(point.y, 0.0, std::max(0.0, size.height - 1 / scale))
        };
        View::performWithoutAnimation([&] {
            loupe_->setPixelScale(scale);
            loupe_->setCenter({std::floor(point_.x * scale) / scale, std::floor(point_.y * scale) / scale});
        });
    }

    void setOpen(bool open) {
        loupe_->setAlpha(open ? 1 : 0);
        loupe_->setTransform(
            open ? lightmorph::Transform3D{} : lightmorph::Transform3D::scale(closedScale, closedScale)
        );
    }

    void finish(std::optional<Color> color) {
        const auto handler = std::exchange(handler_, nullptr);
        if (!handler) {
            return;
        }
        isFinishing_ = true;
        const auto self = shared_from_this();
        if (timer_) {
            timer_->invalidate();
        }
        if (const auto window = this->window()) {
            window->setKeyCommand(this, {});
            if (const auto scene = window->windowScene()) {
                scene->setPrefersDrawnPointer(drewPointer_);
            }
            setUserInteractionEnabled(false);
            View::animate(
                animationDuration,
                0,
                {},
                [&] { setOpen(false); },
                [self](bool) { self->removeFromSuperview(); }
            );
        }
        handler(std::move(color));
    }

    ColorSampler::Handler handler_;
    std::shared_ptr<LoupeView> loupe_;
    std::shared_ptr<HoverGestureRecognizer> hover_;
    std::shared_ptr<HiddenPointer> hiddenPointer_ = std::make_shared<HiddenPointer>();
    std::shared_ptr<Timer> timer_;
    std::weak_ptr<Touch> touch_;
    std::optional<lightmorph::Color> color_;
    lightmorph::Point point_;
    bool drewPointer_ = false;
    bool isFinishing_ = false;
};
} // namespace

void ColorSampler::show(const std::shared_ptr<Window> &window, Handler handler) {
    if (!window || !handler) {
        throw std::invalid_argument("A color sampler needs a window and who takes the color");
    }
    std::make_shared<SamplerView>(std::move(handler))->install(window);
}
} // namespace morphglass
