//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Scene/BackdropLayer.h"
#include "Source/Controllers/ColorPickerViewController/Internal/ColorViews.h"
#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Controllers/ColorPickerViewController/ColorPickerViewController.h"
#include "Morphglass/Controllers/Presentation/PresentationController.h"
#include "Morphglass/Views/ColorWell/ColorWell.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include <iostream>

using namespace morphglass;
using namespace morphglass::testing;
using namespace morphglass::detail::colorPicker;

namespace {
template <class T> std::shared_ptr<T> find(const std::shared_ptr<View> &view, bool visible = true) {
    if (visible && view->isHidden()) {
        return nullptr;
    }
    if (const auto found = std::dynamic_pointer_cast<T>(view)) {
        return found;
    }
    for (const auto &child : view->subviews()) {
        if (const auto found = find<T>(child, visible)) {
            return found;
        }
    }
    return nullptr;
}

struct Receiver final : ColorPickerViewControllerDelegate {
    std::vector<std::pair<std::string, bool>> colors;
    int finished = 0;

    void colorPickerViewControllerDidSelectColor(
        ColorPickerViewController &, const Color &color, bool continuously
    ) override {
        colors.emplace_back(hexOf(color.components()), continuously);
    }

    void colorPickerViewControllerDidFinish(ColorPickerViewController &) override {
        ++finished;
    }
};

void convertsColors() {
    for (const uint32_t value : {0x000000u, 0xFFFFFFu, 0xFF9500u, 0x34C759u, 0x1A0A52u, 0x808080u}) {
        const lightmorph::Color color{
            ((value >> 16) & 255) / 255.f, ((value >> 8) & 255) / 255.f, (value & 255) / 255.f, 1
        };
        require(hexOf(colorOf(hslOf(color))) == hexOf(color), "Hue, saturation and lightness round trip");
        require(hexOf(colorFromHex("#" + hexOf(color)).value()) == hexOf(color), "And the hexadecimal text");
    }
    require(hexOf(colorFromHex("0af").value()) == "00AAFF", "Three digits are a short form");
    require(!colorFromHex("12345") && !colorFromHex("GG0000") && !colorFromHex(""), "Nothing else is");
}

struct PickerStage : ComponentScene {
    std::shared_ptr<ColorPickerViewController> picker = std::make_shared<ColorPickerViewController>();
    std::shared_ptr<Receiver> receiver = std::make_shared<Receiver>();

    PickerStage() : ComponentScene({375, 700}) {
        picker->setDelegate(receiver);
        window->setRootViewController(picker);
        advance(0.1);
    }

    lightmorph::Point at(const std::shared_ptr<View> &view, double x, double y) const {
        const auto center = centerOf(view);
        const auto size = view->bounds().size;
        return {center.x + (x - 0.5) * size.width, center.y + (y - 0.5) * size.height};
    }

    void choose(size_t mode) {
        const auto modes = find<SegmentedControl>(picker->view());
        tap(at(modes, (mode + 0.5) / 3, 0.5));
        advance(0.6);
    }
};

void choosesFromTheGrid() {
    PickerStage stage;
    const auto grid = find<ColorArea>(stage.picker->view());
    stage.tap(stage.at(grid, 0.5 / 12, 0.5 / 10));
    require(stage.receiver->colors.back() == std::pair<std::string, bool>("FEFFFE", false), "The first cell");
    stage.send(PointerPhase::Began, stage.at(grid, 0.5, 0.5));
    stage.advance(0.3);
    stage.send(PointerPhase::Moved, stage.at(grid, 11.5 / 12, 9.5 / 10));
    require(
        stage.receiver->colors.back() == std::pair<std::string, bool>("DEEED4", true),
        "A slide goes on choosing"
    );
    stage.send(PointerPhase::Ended, stage.at(grid, 11.5 / 12, 9.5 / 10));
    require(stage.receiver->colors.back() == std::pair<std::string, bool>("DEEED4", false), "Until it ends");
}

void choosesFromTheSpectrum() {
    PickerStage stage;
    stage.choose(1);
    const auto spectrum = find<ColorArea>(stage.picker->view());
    stage.tap(stage.at(spectrum, 1.0 / 3, 0.5));
    const auto green = stage.picker->selectedColor().components();
    require(green.green > 0.98 && green.red < 0.02 && green.blue < 0.02, "A third across is green");
    stage.tap(stage.at(spectrum, 1.0 / 3, 0.999));
    require(stage.picker->selectedColor().components().green < 0.02, "The bottom is black");
}

void choosesTheOpacity() {
    PickerStage stage;
    stage.picker->setSelectedColor(Color(1, 0, 0));
    const auto slider = find<ColorSlider>(stage.picker->view());
    require(slider && near(slider->value(), 1), "The opacity of an opaque color is full");
    stage.tap({stage.at(slider, 0, 0.5).x + 18 + 0.5 * (375 - 32 - 76 - 16 - 36), stage.centerOf(slider).y});
    const auto color = stage.picker->selectedColor().components();
    require(near(color.alpha, 0.5, 0.02) && near(color.red, 1), "The slider changes it and nothing else");
    stage.picker->setSupportsAlpha(false);
    stage.advance(0.1);
    require(!find<ColorSlider>(stage.picker->view()), "It goes when it is not supported");
}

void choosesComponents() {
    PickerStage stage;
    stage.picker->setSelectedColor(Color(0, 0, 0));
    stage.choose(2);
    const auto sliders = find<SlidersView>(stage.picker->view());
    require(sliders != nullptr, "The third mode shows the components");
    const auto red = find<ColorSlider>(sliders);
    stage.tap({stage.at(red, 0, 0.5).x + 375 - 32 - 76 - 16 - 17, stage.at(red, 0, 0.25).y});
    require(hexOf(stage.picker->selectedColor().components()) == "FF0000", "The end of the first is red");
}

void opensFromAWell() {
    ComponentScene scene({900, 800});
    auto well = std::make_shared<ColorWell>();
    int changes = 0;
    well->setSelectedColor(Color(0, 0, 1));
    well->addAction([&](const auto &) { ++changes; }, ControlEvent::ValueChanged);
    scene.root->view()->addSubview(well);
    well->setFrame({400, 100, 28, 28});
    scene.advance(0.1);
    require(well->sizeThatFits({0, 0}).width == 28, "A well has a size");
    scene.tap({414, 114});
    scene.advance(1);
    const auto picker =
        std::dynamic_pointer_cast<ColorPickerViewController>(scene.root->presentedViewController());
    require(picker != nullptr, "A tap opens the picker");
    require(hexOf(picker->selectedColor().components()) == "0000FF", "On the well's color");
    const auto grid = find<ColorArea>(picker->view());
    const auto center = scene.centerOf(grid);
    scene.tap({center.x - grid->bounds().size.width / 2 + 5, center.y - grid->bounds().size.height / 2 + 5});
    require(changes > 0 && hexOf(well->selectedColor()->components()) == "FEFFFE", "Which changes it");
}

void takesWhatTheWindowShows() {
    ComponentScene scene({900, 800});
    const auto picker = std::make_shared<ColorPickerViewController>();
    const auto receiver = std::make_shared<Receiver>();
    picker->setDelegate(receiver);
    picker->setSelectedColor(Color(0, 0, 1, 0.5f));
    scene.root->present(picker, false);
    scene.advance(0.5);
    const auto corner =
        picker->view()->convertPointToView({picker->view()->bounds().size.width - 38, 43}, scene.window);
    scene.tap(*corner);
    scene.advance(0.5);
    const auto sampler = scene.window->subviews().back();
    require(sampler->layer()->name() == "ColorSampler", "The eyedropper shows the loupe");
    const auto container = picker->presentationController()->containerView();
    require(container->alpha() == 0, "Without the picker over the colors");
    const auto pixels = std::dynamic_pointer_cast<lightmorph::BackdropLayer>(
        sampler->subviews().front()->layer()->sublayers().front()
    );
    pixels->notifyColorMeasured({1, 0, 0, 1});
    scene.tap({50, 50});
    scene.advance(0.6);
    require(
        receiver->colors == std::vector{std::pair<std::string, bool>("FF0000", false)},
        "It takes the color once"
    );
    require(near(picker->selectedColor().components().alpha, 0.5), "And the opacity stays");
    require(container->alpha() == 1 && scene.root->presentedViewController() == picker, "The picker is back");
}

// On a phone the well's picker is a sheet that ends with its last row, and a whole one on its own.
void fitsItsSheet() {
    ComponentScene scene({402, 874});
    TraitCollection traits;
    traits.userInterfaceIdiom = UserInterfaceIdiom::Phone;
    traits.horizontalSizeClass = UserInterfaceSizeClass::Compact;
    scene.scene->setTraitCollection(traits);
    scene.scene->setSafeAreaInsets({62, 0, 34, 0});
    auto well = std::make_shared<ColorWell>();
    scene.root->view()->addSubview(well);
    well->setFrame({16, 100, 28, 28});
    scene.advance(0.1);
    scene.tap({30, 114});
    scene.advance(1.5);
    const auto top = [&] {
        const auto view = scene.root->presentedViewController()->view();
        return view->convertPointToView({0, 0}, scene.window)->y;
    };
    require(near(top(), 236.3, 1.5), "It is as tall as the picker");
    scene.root->dismiss(false);
    scene.advance(0.5);
    scene.root->present(std::make_shared<ColorPickerViewController>(), false);
    scene.advance(1);
    require(near(top(), 62, 1), "Alone it takes the screen");
}
} // namespace

int main() {
    try {
        convertsColors();
        choosesFromTheGrid();
        choosesFromTheSpectrum();
        choosesTheOpacity();
        choosesComponents();
        opensFromAWell();
        takesWhatTheWindowShows();
        fitsItsSheet();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
