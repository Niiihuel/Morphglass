//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Path/PathTopology.h"
#include "Scene/GradientLayer.h"
#include "Scene/ShapeLayer.h"
#include "Source/Colors/Internal/GradientDrawing.h"
#include "Source/Views/ShapeView/PathMeasure.h"
#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Views/GradientView/GradientView.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include <cmath>
#include <iostream>
#include <numbers>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

const Color red(1, 0, 0);
const Color blue(0, 0, 1);

double width(const lightmorph::Path &path) {
    const auto box = path.boundingBox();
    return box ? box->size.width : 0;
}

void measuring() {
    lightmorph::Path path;
    path.moveToPoint({0, 0});
    path.addLineToPoint({30, 0});
    path.addLineToPoint({30, 40});
    path.moveToPoint({100, 0});
    path.addLineToPoint({130, 0});
    const detail::PathMeasure measure(path);
    require(near(measure.length(), 100), "The length is not that of its lines");
    lightmorph::Path part;
    measure.append(10, 50, part);
    const auto box = part.boundingBox();
    require(
        box && near(box->origin.x, 10) && near(box->size.width, 20) && near(box->size.height, 20),
        "A part does not begin and end at its distances"
    );
    const detail::PathMeasure circle(lightmorph::Path::ellipse({0, 0, 20, 20}));
    require(
        near(circle.length(), 20 * std::numbers::pi, 0.1), "A circle is not as long as its circumference"
    );

    // Dashes of 10 with gaps of 10: two in the first 40, moved by the phase.
    lightmorph::Path line;
    line.moveToPoint({0, 0});
    line.addLineToPoint({40, 0});
    const auto dashed = detail::PathMeasure(line).dashed({10}, 0);
    require(near(detail::PathMeasure(dashed).length(), 20), "The dashes are not half of the line");
    require(near(width(dashed), 30), "The last gap is drawn");
    require(
        near(width(detail::PathMeasure(line).dashed({10}, 5)), 35 + 5), "The phase does not move the dashes"
    );
    require(
        near(width(detail::PathMeasure(line).dashed({0, 0}, 0)), 40),
        "A pattern without length hangs or hides"
    );
}

void outlines() {
    const auto capsule = Shape::capsule().path({0, 0, 100, 40});
    const auto box = capsule.boundingBox();
    require(
        box && near(box->size.width, 100) && near(box->size.height, 40),
        "A capsule does not fill its rectangle"
    );
    require(
        near(Shape::circle().path({0, 0, 100, 40}).boundingBox()->origin.x, 30), "A circle is not centered"
    );
    // Corners larger than the rectangle are cut to it.
    const auto large = Shape::roundedRectangle(500).path({0, 0, 60, 60});
    require(
        near(detail::PathMeasure(large).length(), 60 * std::numbers::pi, 0.2),
        "The largest corners do not make a circle"
    );
    const auto inset = Shape::roundedRectangle(20).path({0, 0, 100, 100}, {20, 20, 20, 20}, 5);
    require(near(inset.boundingBox()->origin.x, 5), "The inset outline is not smaller");
    try {
        Shape::custom("none", nullptr);
        require(false, "A shape without an outline is accepted");
    } catch (const std::invalid_argument &) {
    }
}

// Frames of a moving wave whose pieces miss each other by less than the engine's grid resolves.
void strokingAWave() {
    struct Frame {
        int index;
        double scale;
    };

    for (const Frame frame : {Frame{567, 1}, Frame{887, 1}, Frame{694, 2}}) {
        lightmorph::Path path;
        for (int index = 0; index <= 160; ++index) {
            const double x = 300.0 * index / 160;
            const double y = 80 + std::sin(x / 300 * 6.283 + frame.index / 120.0 * 1.2) *
                                      std::sin(x / 300 * 3.1416) * 57.6;
            index == 0 ? path.moveToPoint({x, y}) : path.addLineToPoint({x, y});
        }
        lightmorph::path::TopologyRequest request;
        request.fill = false;
        request.stroke = true;
        request.strokeStyle = {.width = 3, .cap = lightmorph::path::LineCap::Round};
        const auto stroke = lightmorph::path::prepareTopology(path.data(), frame.scale, request, {});
        require(stroke->ok && !stroke->unionSet.empty(), "A line disappears in one frame of its movement");
    }
}

void drawing() {
    ComponentScene scene;
    const auto view = ShapeView::create(Shape::roundedRectangle(10), red);
    view->setFrame({0, 0, 100, 50});
    scene.root->view()->addSubview(view);
    scene.advance();
    const auto fill = std::dynamic_pointer_cast<lightmorph::ShapeLayer>(view->layer()->sublayers()[0]);
    require(
        fill && fill->fills() && fill->fillColor() == lightmorph::Color(1, 0, 0, 1), "The fill has no color"
    );

    // The line goes over the fill, and may stay inside.
    StrokeStyle style;
    style.lineWidth = 6;
    style.isInside = true;
    view->setStrokeStyle(style);
    view->setStroke(ShapeView::Paint(blue));
    require(view->layer()->sublayers().size() == 2, "There is no line");
    const auto line = std::dynamic_pointer_cast<lightmorph::ShapeLayer>(view->layer()->sublayers()[1]);
    require(line && line->stroke() && line->stroke()->width == 6, "The line has another width");
    require(
        near(lightmorph::Path(*line->pathData()).boundingBox()->origin.x, 3), "The line leaves the outline"
    );

    // A gradient is drawn through the outline.
    view->setFill(ShapeView::Paint(Gradient::linear(Gradient::evenly({red, blue}))));
    const auto clip = view->layer()->sublayers()[0];
    require(clip->mask() && clip->sublayers().size() == 1, "The gradient is not cut by the outline");
    view->setFill(std::nullopt);
    view->setStroke(std::nullopt);
    require(view->layer()->sublayers().empty(), "A shape without paint still draws");
}

void animating() {
    ComponentScene scene;
    const auto view = ShapeView::create(Shape::rectangle(), red);
    view->setFrame({0, 0, 100, 100});
    scene.root->view()->addSubview(view);
    view->setTrim(0, 0);
    scene.advance();
    require(view->presentedPath().empty(), "Nothing of the outline should show");
    bool finished = false;
    View::animate(
        1,
        0,
        AnimationOptions(AnimationCurve::Linear),
        [&] { view->setTrim(0, 0.5); },
        [&](bool done) { finished = done; }
    );
    require(view->trimEnd() == 0.5, "The value waits for the animation");
    scene.advance(0.5);
    const double shown = detail::PathMeasure(view->presentedPath()).length();
    require(near(shown, 100, 5), "Half of the animation does not show half of the change");
    scene.advance(0.6);
    require(
        finished && near(detail::PathMeasure(view->presentedPath()).length(), 200), "The outline stops short"
    );

    // Colors and corners move too, and another shape takes its place at once.
    view->setTrim(0, 1);
    View::animate(
        1,
        0,
        AnimationOptions(AnimationCurve::Linear),
        [&] {
            view->setFill(ShapeView::Paint(blue));
            view->setShape(Shape::roundedRectangle(50));
        },
        {}
    );
    scene.advance(0.5);
    const auto fill = std::dynamic_pointer_cast<lightmorph::ShapeLayer>(view->layer()->sublayers()[0]);
    require(
        near(fill->fillColor().red, 0.5, 0.05) && near(fill->fillColor().blue, 0.5, 0.05), "The color jumps"
    );
    const double corners = detail::PathMeasure(view->presentedPath()).length();
    require(corners < 390 && corners > 330, "The corners jump");
    View::animate(1, [&] { view->setShape(Shape::circle()); });
    require(
        near(detail::PathMeasure(view->presentedPath()).length(), 100 * std::numbers::pi, 0.5),
        "Another shape does not replace the one before"
    );
}

void gradients() {
    const auto traits = TraitCollection();
    lightmorph::GradientLayer layer;
    const auto draw = [&](const Gradient &gradient, lightmorph::Rect rect) {
        std::vector<double> data;
        detail::appendGradientData(data, gradient, traits);
        require(
            data.size() == detail::gradientDataSize(gradient), "The numbers of a gradient are miscounted"
        );
        detail::drawGradient(layer, gradient.kind(), data, rect, rect);
    };
    const auto stops = Gradient::evenly({red, blue});
    draw(Gradient::linear(stops), {0, 0, 200, 100});
    require(near(layer.startPoint().y, 0) && near(layer.endPoint().y, 1), "A line down does not go down");
    // Its bands are at a right angle to the diagonal of a wide rectangle.
    draw(Gradient::linear(stops, {0, 0}, {1, 1}), {0, 0, 200, 100});
    const auto slope = lightmorph::Point{
        (layer.endPoint().x - layer.startPoint().x) / 200, (layer.endPoint().y - layer.startPoint().y) / 100
    };
    require(near(slope.x / slope.y, 2), "The bands are not at a right angle to the line");
    // A radius is in points on both axes, and the inner one moves the first stop.
    draw(Gradient::radial(stops, 25, 50), {0, 0, 200, 100});
    require(near(layer.endPoint().x, 0.75) && near(layer.endPoint().y, 1), "A radial gradient is not round");
    require(near(layer.locations()->front(), 0.5), "The inner radius is not kept");
    draw(Gradient::elliptical(stops), {0, 0, 200, 100});
    require(
        near(layer.endPoint().x, 1) && near(layer.endPoint().y, 1), "An ellipse does not reach the edges"
    );
    // Half a turn leaves the other half to its two ends.
    draw(Gradient::angular(stops, 0, std::numbers::pi), {0, 0, 200, 100});
    require(
        near(layer.bounds().size.width, layer.bounds().size.height), "The angles are not measured in a square"
    );
    const auto &locations = *layer.locations();
    require(
        locations.front() == 0 && std::ranges::count(locations, 0.5) == 1 &&
            std::ranges::count(locations, 0.75) == 2 && locations.back() == 0.75 &&
            layer.colors().back().red == 1,
        "What the sweep leaves does not take the nearer color"
    );

    ComponentScene scene;
    const auto view = GradientView::create(Gradient::linear(stops));
    view->setFrame({0, 0, 100, 100});
    scene.root->view()->addSubview(view);
    scene.advance();
    const auto drawn = std::dynamic_pointer_cast<lightmorph::GradientLayer>(view->layer()->sublayers()[0]);
    View::animate(
        1,
        0,
        AnimationOptions(AnimationCurve::Linear),
        [&] { view->setGradient(Gradient::linear(Gradient::evenly({blue, red}))); },
        {}
    );
    scene.advance(0.5);
    require(near(drawn->colors()[0].red, 0.5, 0.05), "The colors of a gradient jump");
    scene.advance(0.6);
    require(drawn->colors()[0].blue == 1, "The gradient does not arrive");
    try {
        Gradient::linear({});
        require(false, "A gradient without colors is accepted");
    } catch (const std::invalid_argument &) {
    }
}
} // namespace

int main() {
    try {
        measuring();
        outlines();
        strokingAWave();
        drawing();
        animating();
        gradients();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
