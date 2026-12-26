//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Animation/ViewAnimation/ViewAnimation.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/StackView/StackView.h"
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

using namespace morphglass;

namespace {
int failures = 0;

void expect(bool value, const std::string &message) {
    if (!value) {
        std::cerr << "FAILED: " << message << '\n';
        ++failures;
    }
}

struct Stage {
    std::vector<std::shared_ptr<View>> boxes;
    std::shared_ptr<StackView> stack;

    explicit Stage(StackViewDistribution distribution, double spacing = 10) {
        for (const auto size :
             {lightmorph::Size{40, 30}, lightmorph::Size{80, 50}, lightmorph::Size{60, 20}}) {
            boxes.push_back(std::make_shared<View>());
            boxes.back()->setFrame({0, 0, size.width, size.height});
        }
        stack = StackView::create(boxes);
        stack->setDistribution(distribution);
        stack->setSpacing(spacing);
    }

    void layout(double width, double height) {
        stack->setFrame({0, 0, width, height});
        stack->layoutIfNeeded();
    }

    void expectFrames(const std::string &name, const std::vector<lightmorph::Rect> &frames) const {
        for (size_t index = 0; index < frames.size(); ++index) {
            const auto view = boxes[index];
            const auto size = view->bounds().size;
            const auto center = view->center();
            const lightmorph::Rect frame{
                center.x - size.width / 2, center.y - size.height / 2, size.width, size.height
            };
            const auto &wanted = frames[index];
            expect(
                std::abs(frame.origin.x - wanted.origin.x) < 0.7 &&
                    std::abs(frame.origin.y - wanted.origin.y) < 0.7 &&
                    std::abs(frame.size.width - wanted.size.width) < 0.7 &&
                    std::abs(frame.size.height - wanted.size.height) < 0.7,
                name + ", view " + std::to_string(index) + ": " + std::to_string(frame.origin.x) + " " +
                    std::to_string(frame.origin.y) + " " + std::to_string(frame.size.width) + " " +
                    std::to_string(frame.size.height)
            );
        }
    }
};

void distributions() {
    Stage equally(StackViewDistribution::FillEqually);
    equally.layout(300, 200);
    equally.expectFrames(
        "fill equally", {{0, 0, 93.33, 200}, {103.33, 0, 93.33, 200}, {206.67, 0, 93.33, 200}}
    );
    Stage proportionally(StackViewDistribution::FillProportionally, 0);
    proportionally.layout(360, 200);
    proportionally.expectFrames(
        "fill proportionally", {{0, 0, 80, 200}, {80, 0, 160, 200}, {240, 0, 120, 200}}
    );
    Stage spacing(StackViewDistribution::EqualSpacing);
    spacing.stack->setAlignment(StackViewAlignment::Center);
    spacing.layout(300, 200);
    spacing.expectFrames("equal spacing", {{0, 85, 40, 30}, {100, 75, 80, 50}, {240, 90, 60, 20}});
    Stage centering(StackViewDistribution::EqualCentering);
    centering.stack->setAlignment(StackViewAlignment::Trailing);
    centering.layout(300, 200);
    centering.expectFrames("equal centering", {{0, 170, 40, 30}, {105, 150, 80, 50}, {240, 180, 60, 20}});
}

void fillFollowsPriorities() {
    Stage stage(StackViewDistribution::Fill);
    stage.stack->setAlignment(StackViewAlignment::Leading);
    stage.boxes[1]->setContentHuggingPriority(200, Axis::Horizontal);
    stage.layout(300, 200);
    stage.expectFrames(
        "the view that hugs least grows", {{0, 0, 40, 30}, {50, 0, 180, 50}, {240, 0, 60, 20}}
    );
    // Laying out again must not take the stretched size as the view's own.
    stage.layout(200, 200);
    stage.expectFrames("its natural size", {{0, 0, 40, 30}, {50, 0, 80, 50}, {140, 0, 60, 20}});
    stage.boxes[0]->setContentCompressionResistancePriority(500, Axis::Horizontal);
    stage.layout(180, 200);
    stage.expectFrames(
        "the view that resists least shrinks", {{0, 0, 20, 30}, {30, 0, 80, 50}, {120, 0, 60, 20}}
    );
    stage.boxes[2]->setFrame({0, 0, 70, 20});
    stage.stack->setNeedsLayout();
    stage.layout(210, 200);
    stage.expectFrames("a new size of its own", {{0, 0, 40, 30}, {50, 0, 80, 50}, {140, 0, 70, 20}});
}

void hiddenViewsTakeNoRoom() {
    Stage stage(StackViewDistribution::EqualSpacing);
    stage.stack->setAxis(Axis::Vertical);
    expect(stage.stack->sizeThatFits({500, 500}) == lightmorph::Size(80, 120), "a column's fitting size");
    stage.layout(100, 120);
    expect(!stage.stack->needsLayout(), "laid out");
    stage.boxes[1]->setHidden(true);
    expect(stage.stack->needsLayout(), "hiding a view lays out the rest");
    expect(
        stage.stack->sizeThatFits({500, 500}) == lightmorph::Size(60, 60), "a hidden view's gap goes with it"
    );
    stage.stack->setCustomSpacing(30, stage.boxes[0]);
    expect(stage.stack->sizeThatFits({500, 500}).height == 80, "custom spacing");
    std::make_shared<View>()->addSubview(stage.boxes[2]);
    expect(stage.stack->arrangedSubviews().size() == 2, "a removed subview is not arranged");
    stage.stack->removeArrangedSubview(stage.boxes[0]);
    expect(stage.boxes[0]->superview() == stage.stack, "a view that is no longer arranged stays a subview");
}

void nestedLabels() {
    auto label = std::make_shared<Label>();
    label->setText("One");
    const auto inner = StackView::create({label});
    const auto outer = StackView::create({inner});
    outer->setAxis(Axis::Vertical);
    const double width = outer->sizeThatFits({500, 500}).width;
    outer->setFrame({0, 0, 300, 100});
    outer->layoutIfNeeded();
    label->setText("One and more");
    expect(outer->needsLayout(), "a label's text reaches the outer stack");
    expect(outer->sizeThatFits({500, 500}).width > width, "a longer label is wider");
    label->setNumberOfLines(0);
    label->setText("A text that needs more than a line in a stack this narrow");
    const auto line = outer->sizeThatFits({5000, 500}).height;
    expect(outer->sizeThatFits({120, 500}).height > line, "text wraps within the stack");
}

void rightToLeft() {
    Stage stage(StackViewDistribution::EqualSpacing);
    stage.stack->setSemanticContentAttribute(SemanticContentAttribute::ForceRightToLeft);
    stage.stack->setAlignment(StackViewAlignment::Leading);
    stage.layout(300, 200);
    stage.expectFrames("right to left", {{260, 0, 40, 30}, {120, 0, 80, 50}, {0, 0, 60, 20}});
}

// Views without a size of their own keep the one they came with when the stack changes in an animation.
void changesSizeInAnAnimation() {
    testing::ComponentScene scene;
    Stage stage(StackViewDistribution::Fill);
    scene.root->view()->addSubview(stage.stack);
    stage.layout(300, 60);
    stage.expectFrames("before an animation", {{0, 0, 140, 60}, {150, 0, 80, 60}, {240, 0, 60, 60}});
    for (const double width : {500.0, 300.0}) {
        View::animateSpring(0.35, 0, 0, 0, {}, [&] { stage.layout(width, 60); });
        for (int frame = 0; frame < 20; ++frame) {
            scene.advance();
        }
        scene.advance(1);
    }
    stage.expectFrames("after two animations", {{0, 0, 140, 60}, {150, 0, 80, 60}, {240, 0, 60, 60}});
}
} // namespace

int main() {
    changesSizeInAnAnimation();
    distributions();
    fillFollowsPriorities();
    hiddenViewsTakeNoRoom();
    nestedLabels();
    rightToLeft();
    return failures == 0 ? 0 : 1;
}
