//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/TextField/TextField.h"
#include "Morphglass/Views/Toolbar/Toolbar.h"
#include "Tests/Support/ComponentScene.h"
#include <iostream>
#include <stdexcept>

using namespace morphglass;
using namespace morphglass::testing;

namespace {
void require(bool condition, const char *message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

std::shared_ptr<TextField> fieldIn(ComponentScene &scene, double y = 100) {
    auto field = std::make_shared<TextField>();
    scene.root->view()->addSubview(field);
    field->setFrame({20, y, 300, 34});
    return field;
}

std::shared_ptr<View> viewOfHeight(double height) {
    auto view = std::make_shared<View>();
    view->setBounds({0, 0, 0, height});
    return view;
}

// The top of a view in the scene.
double topOf(const std::shared_ptr<View> &view) {
    return view->convertPointToView({0, 0}, view->window()).value().y;
}

void overTheKeyboard() {
    ComponentScene scene;
    scene.scene->setSafeAreaInsets({50, 0, 34, 0});
    const auto field = fieldIn(scene);
    const auto bar = viewOfHeight(44);
    field->setInputAccessoryView(bar);
    require(!bar->window(), "It shows without an input");

    field->becomeFirstResponder();
    scene.scene->setKeyboardHeight(300, true);
    require(topOf(bar) > 750, "The bar does not come from below");
    scene.advance(1);
    require(topOf(bar) == 456 && bar->bounds().size.width == 400, "The bar is not over the keyboard");
    require(scene.root->view()->safeAreaInsets() == EdgeInsets{50, 0, 344, 0}, "The page lies under the bar");
    require(scene.scene->wantsSystemKeyboard(), "A bar takes the keyboard away");

    // The hosts tell of their own bars at any time.
    scene.scene->setSafeAreaInsets({40, 0, 30, 0});
    require(scene.scene->safeAreaInsets() == EdgeInsets{40, 0, 344, 0}, "The bars take the keyboard's room");

    // Without a keyboard on the screen, it rests over the bars.
    scene.scene->setKeyboardHeight(0);
    scene.advance();
    require(topOf(bar) == 726, "The bar does not rest over the home indicator");

    field->resignFirstResponder();
    require(bar->window() && scene.scene->safeAreaInsets().bottom == 30, "It does not leave with its motion");
    scene.advance(2);
    require(!bar->window(), "The bar lingers");
    require(!scene.scene->hasPendingUpdatesBesidesTimers(), "Something goes on moving");
}

void inPlaceOfTheKeyboard() {
    ComponentScene scene;
    const auto field = fieldIn(scene);
    const auto keyboard = viewOfHeight(220);
    int pressed = 0;
    const auto key = std::make_shared<Button>();
    keyboard->addSubview(key);
    key->setFrame({100, 100, 100, 40});
    key->addAction([&](const auto &) { ++pressed; }, ControlEvent::TouchUpInside);

    field->becomeFirstResponder();
    scene.scene->setKeyboardHeight(300);
    require(scene.scene->wantsSystemKeyboard(), "There is no keyboard");
    field->setInputView(keyboard);
    require(!scene.scene->wantsSystemKeyboard(), "The system's keyboard stays");
    scene.scene->setKeyboardHeight(0);
    scene.advance(1);
    require(topOf(keyboard) == 580, "It does not come up");
    require(scene.scene->safeAreaInsets().bottom == 220, "The page does not make room for it");

    scene.tap({150, 700});
    require(pressed == 1 && field->isFirstResponder(), "Its keys do not work, or take the focus");
    scene.tap({150, 300});
    require(pressed == 1 && scene.window->isKeyWindow(), "The page under it does not get its touches");

    // The view that was being typed in goes away.
    field->removeFromSuperview();
    scene.advance(2);
    require(
        !keyboard->window() && scene.scene->safeAreaInsets().bottom == 0, "The keyboard stays without a field"
    );
}

// A page gives all of its fields the same bar.
class Page final : public ViewController {
    public:
    std::shared_ptr<View> inputAccessoryView() const override {
        return bar;
    }

    std::shared_ptr<Toolbar> bar = std::make_shared<Toolbar>();
};

void ofThePage() {
    ComponentScene scene;
    const auto page = std::make_shared<Page>();
    page->bar->setItems(
        {BarButtonItem::flexibleSpace(), BarButtonItem::systemItem(BarButtonSystemItem::Done, nullptr)}
    );
    scene.window->setRootViewController(page);
    scene.root = page;
    const auto first = fieldIn(scene, 100);
    const auto second = fieldIn(scene, 200);
    first->becomeFirstResponder();
    scene.advance(1);
    const double top = topOf(page->bar);
    require(page->bar->window() && top < 800, "The page's bar does not show");
    second->becomeFirstResponder();
    require(topOf(page->bar) == top && !page->bar->hasPendingAnimations(), "The bar moves between fields");
    // As in iOS 27, its glass is as tall as a toolbar's and a bit over the bar.
    require(top == 754 && scene.scene->safeAreaInsets().bottom == 44, "The toolbar is not where Apple's is");
    const auto glass = page->bar->subviews().front();
    require(
        page->bar->bounds().size == lightmorph::Size{400, 48} && glass->center().x == 400 - 16 - 24,
        "Its glass is not as far from the side as Apple's"
    );

    // Another bar takes its place, and it may come back before it has left.
    const auto own = viewOfHeight(80);
    first->setInputAccessoryView(own);
    first->becomeFirstResponder();
    require(own->window() && !page->bar->window(), "One bar does not take the place of the other at once");
    scene.advance(0.05);
    second->becomeFirstResponder();
    scene.advance(2);
    require(!own->window() && page->bar->window() && topOf(page->bar) == top, "The bars mix");

    // It comes back while it leaves.
    second->resignFirstResponder();
    scene.advance(0.05);
    const double leaving = topOf(page->bar);
    require(leaving > top && leaving < 800, "The bar does not leave with a motion");
    second->becomeFirstResponder();
    require(topOf(page->bar) == leaving, "The bar jumps");
    scene.advance(2);
    require(topOf(page->bar) == top, "The bar does not come back");

    auto traits = scene.scene->traitCollection();
    traits.userInterfaceIdiom = UserInterfaceIdiom::Mac;
    scene.scene->setTraitCollection(traits);
    scene.advance(2);
    require(!page->bar->window(), "A Mac shows a bar for a keyboard that it does not have");
}
} // namespace

int main() {
    try {
        overTheKeyboard();
        inPlaceOfTheKeyboard();
        ofThePage();
        std::cout << "Input view tests passed\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
