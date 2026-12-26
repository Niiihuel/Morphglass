//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Morphglass/Controllers/Presentation/SheetPresentationController.h"
#include "Morphglass/Views/Button/Button.h"

namespace {
using namespace morphglass;
using namespace morphglass::testing;

struct Counter : View {
    int changes = 0;

    void tintColorDidChange() override {
        ++changes;
    }
};

lightmorph::Color tintOf(const View &view) {
    return view.tintColor().components(view.traitCollection());
}

void dimsTheTint() {
    const auto parent = std::make_shared<View>();
    const auto child = std::make_shared<Counter>();
    const auto own = std::make_shared<Counter>();
    const auto normal = std::make_shared<Counter>();
    for (const auto &view : {child, own, normal}) {
        parent->addSubview(view);
    }
    own->setTintColor(Color(1, 0, 0, 1));
    normal->setTintAdjustmentMode(TintAdjustmentMode::Normal);
    parent->setTintColor(Color(0.5f, 0.1f, 0.9f, 1));
    for (const auto &view : {child, own, normal}) {
        view->changes = 0;
    }
    parent->setTintAdjustmentMode(TintAdjustmentMode::Dimmed);
    require(child->tintAdjustmentMode() == TintAdjustmentMode::Dimmed, "The mode is not inherited");
    require(child->changes == 1 && own->changes == 1, "A view with an inherited mode does not hear of it");
    require(normal->changes == 0, "A view with its own mode hears of another");
    // What UIKit gives for this color.
    const auto gray = tintOf(*child);
    require(near(gray.red, 0x5A / 255.0, 0.005) && near(gray.alpha, 0.8), "The gray is not UIKit's");
    require(gray.red == gray.green && gray.green == gray.blue, "The dimmed tint has a color");
    require(near(tintOf(*normal).blue, 0.9), "A view of the normal mode is dimmed");
    child->removeFromSuperview();
    require(child->changes == 2 && tintOf(*child).alpha == 1, "A view that leaves stays dimmed");
    parent->setTintAdjustmentMode(TintAdjustmentMode::Automatic);
    require(near(tintOf(*own).red, 1) && own->changes == 2, "The tint does not come back");
}

void dimsBeneathAlerts() {
    ComponentScene f;
    const auto button = std::make_shared<Button>();
    ButtonConfiguration configuration;
    configuration.style = ButtonConfiguration::Style::Tinted;
    configuration.title = "Title";
    button->setConfiguration(configuration);
    button->setFrame({20, 100, 120, 44});
    f.root->view()->addSubview(button);
    f.advance(0.1);
    const auto title = [&] {
        return button->titleLabel()->textColor().components(button->traitCollection());
    };
    const auto before = title();
    f.root->present(AlertController::create("Title", "Message", AlertController::Style::Alert));
    f.advance(1);
    require(button->tintAdjustmentMode() == TintAdjustmentMode::Dimmed, "An alert does not dim");
    require(!(title() == before), "A configured button keeps its look");
    f.root->dismiss();
    f.advance(1);
    require(button->tintAdjustmentMode() == TintAdjustmentMode::Normal, "The tint stays dimmed");
    require(title() == before, "The button does not get its look back");
}

void sheetsDimAtTheirDetents() {
    ComponentScene f({400, 800});
    const auto controller = std::make_shared<ViewController>();
    controller->setModalPresentationStyle(PresentationStyle::PageSheet);
    const auto sheet = controller->sheetPresentationController();
    sheet->setDetents(
        {SheetPresentationController::Detent::medium(), SheetPresentationController::Detent::large()}
    );
    sheet->setLargestUndimmedDetentIdentifier(SheetPresentationController::mediumDetentIdentifier);
    f.root->present(controller);
    f.advance(1);
    const auto mode = [&] { return f.root->view()->tintAdjustmentMode(); };
    require(mode() == TintAdjustmentMode::Normal, "An undimmed detent dims");
    sheet->animateChanges([&] {
        sheet->setSelectedDetentIdentifier(SheetPresentationController::largeDetentIdentifier);
    });
    f.advance(1);
    require(mode() == TintAdjustmentMode::Dimmed, "The large detent does not dim");
    f.root->dismiss();
    f.advance(1);
    require(mode() == TintAdjustmentMode::Normal, "The tint stays dimmed after a sheet");
}
} // namespace

int main() {
    try {
        dimsTheTint();
        dimsBeneathAlerts();
        sheetsDimAtTheirDetents();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
