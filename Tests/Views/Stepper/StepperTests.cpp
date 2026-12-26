//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Views/Stepper/Stepper.h"
#include <functional>
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

std::shared_ptr<View> named(const std::shared_ptr<View> &view, const std::string &name) {
    if (view->layer()->name() == name) {
        return view;
    }
    for (const auto &child : view->subviews()) {
        if (auto found = named(child, name)) {
            return found;
        }
    }
    return nullptr;
}

// The half under the finger shows it at once and as a whole, and the line between the halves stays.
void held() {
    for (const bool reversed : {false, true}) {
        ComponentScene f;
        const auto stepper = std::make_shared<Stepper>();
        stepper->setSemanticContentAttribute(
            reversed ? SemanticContentAttribute::ForceRightToLeft : SemanticContentAttribute::ForceLeftToRight
        );
        stepper->setValue(5);
        stepper->setFrame({50, 100, 94, 32});
        f.root->view()->addSubview(stepper);
        f.advance();
        const auto highlight = named(stepper, "StepperHighlight");
        const auto divider = named(stepper, "StepperDividerPill");
        const auto capsule = named(stepper, "StepperCapsule");
        require(highlight && divider && capsule, "Something is missing");
        require(highlight->alpha() == 0, "It is highlighted without a finger");

        f.send(PointerPhase::Began, {70, 116});
        require(highlight->alpha() == 1 && highlight->center().x < 47, "The left half does not show it");
        require(divider->alpha() == 1, "The line left");
        f.send(PointerPhase::Moved, {130, 116});
        require(highlight->alpha() == 1 && highlight->center().x > 47, "The right half does not show it");
        require(
            near(highlight->center().x + highlight->bounds().size.width / 2, capsule->bounds().size.width),
            "The highlight does not reach the end"
        );
        f.send(PointerPhase::Ended, {130, 116});
        require(highlight->alpha() == 0, "The highlight stays");
        require(stepper->value() == (reversed ? 4 : 6), "It counted the wrong way");
    }
}

// Images replace the capsule, and it returns without them.
void images() {
    ComponentScene f;
    const auto stepper = std::make_shared<Stepper>();
    stepper->setFrame({50, 100, 94, 32});
    f.root->view()->addSubview(stepper);
    f.advance();
    const auto capsule = named(stepper, "StepperCapsule");
    stepper->setBackgroundImage(Image::systemNamed("plus"), ControlState::Normal);
    f.advance();
    require(capsule->isHidden(), "The capsule is under the images");
    stepper->setBackgroundImage(nullptr, ControlState::Normal);
    f.advance();
    require(!capsule->isHidden(), "The capsule did not return");
}

void repeats() {
    ComponentScene f;
    const auto stepper = std::make_shared<Stepper>();
    stepper->setMaximumValue(3);
    stepper->setFrame({50, 100, 94, 32});
    f.root->view()->addSubview(stepper);
    f.advance();
    f.send(PointerPhase::Began, {130, 116});
    f.advance(0.6);
    require(stepper->value() == 1, "Holding it does not count");
    f.advance(3);
    require(stepper->value() == 3, "It went past its maximum");
    require(named(stepper, "StepperHighlight")->alpha() == 0, "A half that does nothing is highlighted");
    f.send(PointerPhase::Ended, {130, 116});
    require(stepper->value() == 3, "Letting it go counted once more");
}
} // namespace

int main() {
    try {
        held();
        images();
        repeats();
        std::cout << "Stepper tests passed\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
