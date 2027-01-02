//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Source/Views/Widget/WidgetIntroduction.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Source/Views/Widget/WidgetBadge.h"
#include "Source/Views/Widget/WidgetColors.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace morphglass::detail::widget {
namespace {
using lightmorph::Point;
using lightmorph::Rect;

// Measured on macOS 27, from the card's corner.
constexpr double cardRadius = 8;
constexpr double textLeft = 20;
constexpr double textWidth = 166;
constexpr double titleTop = 23;
constexpr double titleSize = 15;
constexpr double bodyTop = 46;
// Under a title that takes more than a line.
constexpr double bodyGap = 4;
constexpr double bodySize = 12;
constexpr double closeSymbolSize = 11;
// Of the desktop that is drawn, where the rest is from its corner.
const Rect sceneFrame{197, 20, 256, 140};
constexpr double sceneRadius = 3;
constexpr double tileSide = 30;
constexpr double tileRadius = 4;
constexpr Point firstTile{10, 17};
constexpr double tileStep = 33;
const Rect galleryFrame{40, 72.5, 178, 80};
constexpr double pictureSide = 18;
constexpr Point pictureOrigin{173, 81};
// How large the tile is in the gallery, and under the pointer.
constexpr double pictureScale = pictureSide / tileSide;
constexpr double heldScale = 0.7;
// Of the pointer, before, at the picture and where it lets go, and of the tile from it.
constexpr Point pointerRest{158, 120};
constexpr Point pointerPicture{185, 95};
constexpr Point pointerPlace{98, 35};
constexpr Point heldOffset{-3.5, -4.3};
// How much light is over the desktop: in a tile or in the gallery, in what is in the gallery, and in what the
// pointer holds there.
constexpr float lights[] = {0.19F, 0.35F, 0.41F};
// What is done after the last step: the pointer goes to a picture, lifts it, takes it to the desktop, the
// gallery leaves as it grows, its place shows, it is dropped, the gallery comes back, the pointer goes back,
// and the tile fades for the next time.
constexpr double waits[] = {3.53, 0.7, 0.5, 0.27, 0.23, 0.8, 0.2, 2.77, 0.2};
constexpr double firstWait = 1.8;

// The desktop's colors in a part of it, with some light over them.
Gradient desktop(Rect frame, float light) {
    const auto lit = [light](float red, float green, float blue) {
        return Color(
            lightmorph::Color{
                std::min(red + light, 1.F), std::min(green + light, 1.F), std::min(blue + light, 1.F), 1
            }
        );
    };
    const double top = -frame.origin.y / frame.size.height;
    return Gradient::linear(
        {{lit(0.416F, 0.678F, 0.812F), 0}, {lit(0.58F, 0.353F, 0.616F), 1}},
        {0.5, top},
        {0.5, top + sceneFrame.size.height / frame.size.height}
    );
}

std::shared_ptr<ShapeView> addShape(View &view, Rect frame, double radius, ShapeView::Paint fill) {
    const auto shape = ShapeView::create(Shape::roundedRectangle(radius), std::move(fill));
    shape->setFrame(frame);
    view.addSubview(shape);
    return shape;
}

Rect around(Point middle, double side) {
    return {middle.x - side / 2, middle.y - side / 2, side, side};
}

// The tip is at the corner of its frame.
lightmorph::Path arrow(Rect, const std::vector<double> &) {
    lightmorph::Path path;
    path.moveToPoint({0, 0});
    for (const lightmorph::path::Vec2 point :
         {lightmorph::path::Vec2{0, 7.2}, {1.7, 5.7}, {2.9, 8.4}, {4.1, 7.9}, {2.9, 5.3}, {5.1, 5.1}}) {
        path.addLineToPoint(point);
    }
    path.closeSubpath();
    return path;
}

// The round button that puts the card away.
class Close final : public Control {
    public:
    void install() {
        setAccessibilityLabel(Localization::text("Close"));
        setBackgroundColor(tone(0.867F, 0.42F, 1, 1));
        layer()->setCornerRadius(Badge::side / 2);
        layer()->setShadowOpacity(0.15F);
        layer()->setShadowRadius(4);
        layer()->setShadowOffset({0, 1});
        const auto symbol = std::make_shared<ImageView>(Image::systemNamed(
            "xmark", ImageSymbolConfiguration::withPointSize(closeSymbolSize, ImageSymbolWeight::Semibold)
        ));
        symbol->setTintColor(tone(0, 1, 1, 1));
        symbol->setContentGravity(lightmorph::ContentGravity::Center);
        symbol->setUserInteractionEnabled(false);
        symbol->setFrame({0, 0, Badge::side, Badge::side});
        addSubview(symbol);
    }
};
} // namespace

std::shared_ptr<Introduction> Introduction::create(std::function<void()> close) {
    const auto introduction = std::make_shared<Introduction>();
    introduction->install(std::move(close));
    return introduction;
}

Introduction::~Introduction() {
    if (timer_) {
        timer_->invalidate();
    }
}

void Introduction::install(std::function<void()> close) {
    const auto card = std::make_shared<View>();
    card->setBackgroundColor(tone(0, 1, 0.05F, 0.144F));
    card->layer()->setCornerRadius(cardRadius);
    card->setFrame({overhang, overhang, size.width - overhang, size.height - overhang});
    addSubview(card);
    const auto addText = [&](const char *text, double size, FontWeight weight, double top) {
        const auto label = std::make_shared<Label>();
        label->setText(Localization::text(text));
        label->setFont(Font::systemFont(size, weight));
        label->setTextColor(tone(0, 1, 1, 1));
        label->setNumberOfLines(0);
        label->setFrame({textLeft, top, textWidth, std::ceil(label->sizeThatFits({textWidth, 1e4}).height)});
        card->addSubview(label);
        return top + label->frame().size.height;
    };
    const double titleBottom = addText("Widgets on Desktop", titleSize, FontWeight::Bold, titleTop);
    addText(
        "Drag a widget from this gallery to any place of the desktop, or press it to add it beside the "
        "others.",
        bodySize,
        FontWeight::Regular,
        std::max(bodyTop, titleBottom + bodyGap)
    );
    const auto scene = std::make_shared<View>();
    scene->setUserInteractionEnabled(false);
    scene->setClipsToBounds(true);
    scene->layer()->setCornerRadii({sceneRadius, 0, 0, sceneRadius});
    scene->setFrame(sceneFrame);
    card->addSubview(scene);
    installScene(scene);
    const auto button = std::make_shared<Close>();
    button->install();
    button->setFrame({0, 0, Badge::side, Badge::side});
    button->addAction([close = std::move(close)](const auto &) { close(); }, ControlEvent::TouchUpInside);
    addSubview(button);
}

void Introduction::installScene(const std::shared_ptr<View> &scene) {
    addShape(*scene, scene->bounds(), 0, desktop(scene->bounds(), 0));
    const auto addLit = [](View &view, Rect frame, double radius, float light, Point corner = {}) {
        const Rect whole{
            frame.origin.x + corner.x, frame.origin.y + corner.y, frame.size.width, frame.size.height
        };
        return addShape(view, frame, radius, desktop(whole, light));
    };
    // The menu bar.
    double x = 5;
    for (const double width : {2.5, 9., 6., 7., 5., 8.}) {
        addLit(*scene, {x, 5.5, width, 1.5}, 0.75, lights[1]);
        x += width + 4;
    }
    x = 251;
    for (const double width : {10., 2., 2., 2.}) {
        addLit(*scene, {x - width, 5.5, width, 1.5}, 0.75, lights[1]);
        x -= width + 4;
    }
    for (const auto &frame :
         {Rect{firstTile.x, firstTile.y, tileSide, tileSide},
          {firstTile.x + tileStep, firstTile.y, tileSide, tileSide},
          {firstTile.x, firstTile.y + tileStep, tileStep + tileSide, tileSide}}) {
        addLit(*scene, frame, tileRadius, lights[0]);
    }
    place_ = ShapeView::create(Shape::roundedRectangle(tileRadius), std::nullopt);
    const Rect place{firstTile.x + 2 * tileStep, firstTile.y, tileSide, tileSide};
    place_->setFrame(place);
    place_->setStroke(desktop(place, lights[0]));
    place_->setStrokeStyle({.lineWidth = 1, .isInside = true});
    place_->setAlpha(0);
    scene->addSubview(place_);

    gallery_ = std::make_shared<View>();
    gallery_->setFrame(galleryFrame);
    scene->addSubview(gallery_);
    const auto addPart = [&](Rect frame, double radius) {
        frame.origin.x -= galleryFrame.origin.x;
        frame.origin.y -= galleryFrame.origin.y;
        return addLit(*gallery_, frame, radius, lights[1], galleryFrame.origin);
    };
    const auto addShade = [&](Rect frame, double radius, float alpha) {
        addShape(*gallery_, frame, radius, Color(lightmorph::Color{0, 0, 0, alpha}));
    };
    addLit(*gallery_, gallery_->bounds(), 5, lights[0], galleryFrame.origin);
    addPart({44, 76.5, 35, 5}, 2.5);
    addShade({4, 12.5, 35, 7}, 1.5, 0.06F);
    double y = 23;
    for (const double width : {9., 7., 11., 8., 13., 7.}) {
        addShade({5, y, 5, 5}, 1.5, 0.07F);
        addShade({12, y + 1.75, width, 1.5}, 0.75, 0.07F);
        y += 8.2;
    }
    addShade({42.5, 0, 0.5, galleryFrame.size.height}, 0, 0.07F);
    addShade({48, 4, 9, 1.5}, 0.75, 0.07F);
    addShade({48, 56, 14, 1.5}, 0.75, 0.07F);
    for (const auto &frame :
         {Rect{89, 81, pictureSide, pictureSide},
          {110, 81, pictureSide, pictureSide},
          {131, 81, 39, 39},
          {194, 81, pictureSide, pictureSide},
          {89, 102, 39, pictureSide},
          {173, 102, pictureSide, pictureSide},
          {194, 102, pictureSide, pictureSide},
          {89, 133, 39, pictureSide},
          {131, 133, 39, pictureSide},
          {173, 133, 39, pictureSide}}) {
        addPart(frame, 2.5);
    }
    picture_ = addPart({pictureOrigin.x, pictureOrigin.y, pictureSide, pictureSide}, 2.5);

    tile_ = ShapeView::create(Shape::roundedRectangle(tileRadius), std::nullopt);
    tile_->setBounds({0, 0, tileSide, tileSide});
    tile_->setAlpha(0);
    scene->addSubview(tile_);
    pointer_ = ShapeView::create(Shape::custom("WidgetIntroductionArrow", arrow), Color::black());
    pointer_->setStroke(Color::white());
    pointer_->setStrokeStyle({.lineWidth = 0.6});
    pointer_->setFrame({pointerRest.x, pointerRest.y, 5, 9});
    scene->addSubview(pointer_);
}

void Introduction::didMoveToWindow() {
    View::didMoveToWindow();
    if (timer_) {
        timer_->invalidate();
        timer_.reset();
    }
    // Only the drawing at rest for who wants less motion.
    if (window() && !traitCollection().accessibilityReduceMotion) {
        wait();
    }
}

void Introduction::wait() {
    const double time = timer_ || step_ > 0 ? waits[step_] : firstWait;
    timer_ = Timer::create(time, false, [weak = weak_from_this()](Timer &) {
        if (const auto self = std::static_pointer_cast<Introduction>(weak.lock())) {
            self->play();
            self->step_ = (self->step_ + 1) % std::size(waits);
            self->wait();
        }
    });
    window()->eventDispatcher()->addTimer(timer_);
}

void Introduction::moveTile(Point middle, bool isInGallery) {
    tile_->setCenter(middle);
    tile_->setFill(desktop(around(middle, tileSide), lights[isInGallery ? 2 : 0]));
}

void Introduction::play() {
    const auto movePointer = [this](Point point, double duration, bool holds) {
        View::animateSpring(duration, 0, 0, 0, {}, [this, point, holds] {
            pointer_->setFrame({point.x, point.y, 5, 9});
            if (holds) {
                moveTile({point.x + heldOffset.x, point.y + heldOffset.y}, false);
            }
        });
    };
    const auto scaleTile = [this](double scale) {
        tile_->setTransform(lightmorph::Transform3D::scale(scale, scale));
    };
    switch (step_) {
        case 0:
            movePointer(pointerPicture, 0.45, false);
            break;
        case 1:
            View::performWithoutAnimation([&] {
                picture_->setHidden(true);
                tile_->setAlpha(1);
                scaleTile(pictureScale);
                moveTile({pictureOrigin.x + pictureSide / 2, pictureOrigin.y + pictureSide / 2}, true);
            });
            View::animateSpring(0.2, 0, 0, 0, {}, [&] {
                scaleTile(heldScale);
                moveTile({pointerPicture.x + heldOffset.x, pointerPicture.y + heldOffset.y}, true);
            });
            break;
        case 2:
            movePointer(pointerPlace, 0.75, true);
            break;
        case 3:
            View::animateSpring(0.3, 0, 0, 0, {}, [&] { scaleTile(1); });
            View::animate(0.2, [this] { gallery_->setAlpha(0); });
            break;
        case 4:
            View::animate(0.1, [this] { place_->setAlpha(1); });
            break;
        case 5:
            View::animateSpring(0.25, 0, 0, 0, {}, [this] {
                moveTile({firstTile.x + 2 * tileStep + tileSide / 2, firstTile.y + tileSide / 2}, false);
            });
            View::animate(0.15, [this] { place_->setAlpha(0); });
            break;
        case 6:
            picture_->setHidden(false);
            View::animate(0.3, [this] { gallery_->setAlpha(1); });
            break;
        case 7:
            movePointer(pointerRest, 0.9, false);
            break;
        default:
            View::animate(0.2, [this] { tile_->setAlpha(0); });
    }
}
} // namespace morphglass::detail::widget
