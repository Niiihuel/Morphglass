//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/ControlTile/ControlTileDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/NowPlaying/NowPlayingDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "Morphglass/Views/ControlTile/ControlTile.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/NowPlayingView/NowPlayingView.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include <string>

using namespace morphglass;

namespace {
// Between the starts of two of the places of the grid.
constexpr double pitch = 64 + ControlTile::spacing;

void place(
    const std::shared_ptr<View> &grid,
    const std::shared_ptr<View> &view,
    int column,
    int row,
    lightmorph::Size size
) {
    grid->addSubview(view);
    view->setFrame({column * pitch, row * pitch, size.width, size.height});
}

std::shared_ptr<View> makeMusic(lightmorph::Size size) {
    auto glass = std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(GlassEffectStyle::Regular));
    glass->setContinuousCornerRadius(32);
    const auto player = makeNowPlayingTileDemo();
    player->setFrame({0, 0, size.width, size.height});
    glass->contentView()->addSubview(player);
    return glass;
}
} // namespace

std::shared_ptr<ViewController> makeControlTileDemo() {
    const auto caption = makeStageCaption("The disc turns it on, and the rest opens its details");
    const auto say = [weak = std::weak_ptr(caption)](std::string text) {
        if (const auto label = weak.lock()) {
            label->setText(std::move(text));
        }
    };
    const auto grid = std::make_shared<View>();
    const auto tile = [&](const char *symbol, const char *title, ControlTileSize size, int column, int row) {
        const auto result = ControlTile::create(symbol, title, size);
        result->addAction(
            [say, title](const auto &control) {
                const bool on = static_cast<const ControlTile &>(*control).isOn();
                say(std::string(title) + (on ? " is on" : " is off"));
            },
            ControlEvent::ValueChanged
        );
        place(grid, result, column, row, result->sizeThatFits({}));
        return result;
    };
    const auto wifi = tile("wifi", "Wi-Fi", ControlTileSize::Medium, 0, 0);
    wifi->setSubtitle("Home");
    wifi->setOn(true);
    wifi->setDetailHandler([say] { say("The networks nearby"); });
    tile("bluetooth", "Bluetooth", ControlTileSize::Small, 0, 1)->setOn(true);
    tile("flashlight.off.fill", "Flashlight", ControlTileSize::Small, 1, 1);
    const auto lights = tile("house.fill", "Living Room", ControlTileSize::Large, 0, 2);
    lights->setSubtitle("3 lights");
    lights->setOnTintColor(Color::systemOrange());
    lights->setOn(true);
    tile("moon.fill", "Do Not Disturb", ControlTileSize::Medium, 2, 2)->setOnTintColor(Color::systemIndigo());
    const auto camera = tile("camera.fill", "Camera", ControlTileSize::Small, 2, 3);
    camera->setToggle(false);
    camera->setAction([say](const auto &) { say("A button does something and stays as it is"); });
    tile("lock.fill", "Lock", ControlTileSize::Small, 3, 3)->setEnabled(false);
    const auto large = lights->sizeThatFits({});
    place(grid, makeMusic(large), 2, 0, large);
    return makeGalleryStage(
        {{.title = "Control Center",
          .content = grid,
          .size = lightmorph::Size{4 * pitch - ControlTile::spacing, 4 * pitch - ControlTile::spacing},
          .photograph = GalleryWallpaper::Mountains,
          .caption = caption}}
    );
}
