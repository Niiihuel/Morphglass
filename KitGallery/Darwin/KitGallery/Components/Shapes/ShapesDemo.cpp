//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Shapes/ShapesDemo.h"
#include "Morphglass/Views/GradientView/GradientView.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Morphglass/Views/Slider/Slider.h"
#include "Morphglass/Views/StackView/StackView.h"
#include <cmath>
#include <numbers>

using namespace morphglass;

namespace {
constexpr double pi = std::numbers::pi;

Shape star(double points, double depth) {
    return Shape::custom(
        "star",
        [](lightmorph::Rect rect, const std::vector<double> &numbers) {
            lightmorph::Path path;
            const double radius = std::min(rect.size.width, rect.size.height) / 2;
            const double x = rect.origin.x + rect.size.width / 2;
            const double y = rect.origin.y + rect.size.height / 2;
            const int corners = 2 * static_cast<int>(std::lround(numbers[0]));
            for (int corner = 0; corner < corners; ++corner) {
                const double angle = -pi / 2 + 2 * pi * corner / corners;
                const double distance = corner % 2 == 0 ? radius : radius * numbers[1];
                const lightmorph::path::Vec2 point{
                    x + distance * std::cos(angle), y + distance * std::sin(angle)
                };
                if (corner == 0) {
                    path.moveToPoint(point);
                } else {
                    path.addLineToPoint(point);
                }
            }
            path.closeSubpath();
            return path;
        },
        {points, depth}
    );
}

std::shared_ptr<StackView> row(const std::vector<std::shared_ptr<View>> &views) {
    auto stack = std::make_shared<StackView>();
    stack->setDistribution(StackViewDistribution::FillEqually);
    stack->setSpacing(12);
    stack->setLayoutMargins({16, 16, 16, 16});
    stack->setLayoutMarginsRelativeArrangement(true);
    for (const auto &view : views) {
        stack->addArrangedSubview(view);
    }
    return stack;
}

// Views one over the other.
class Overlay final : public View {
    protected:
    void layoutSubviews() override {
        const auto size = bounds().size;
        for (const auto &view : subviews()) {
            view->setBounds({0, 0, size.width - 32, size.height - 32});
            view->setCenter({size.width / 2, size.height / 2});
        }
    }
};

// Keeps the dashes of a line moving while the page shows it.
class Ants final : public View {
    public:
    void create() {
        line_ = ShapeView::create(Shape::roundedRectangle(24), std::nullopt);
        line_->setStroke(ShapeView::Paint(Color::systemBlue()));
        addSubview(line_);
    }

    protected:
    void layoutSubviews() override {
        const auto size = bounds().size;
        line_->setFrame({16, 16, size.width - 32, size.height - 32});
    }

    void didMoveToWindow() override {
        View::didMoveToWindow();
        if (!window()) {
            return;
        }
        performWithoutAnimation([this] { setPhase(0); });
        View::animate(0.6, 0, AnimationOptions(AnimationCurve::Linear, 0), [this] { setPhase(-20); }, {});
    }

    private:
    void setPhase(double phase) {
        StrokeStyle style;
        style.lineWidth = 3;
        style.lineCap = lightmorph::path::LineCap::Round;
        style.dash = {10, 10};
        style.dashPhase = phase;
        style.isInside = true;
        line_->setStrokeStyle(style);
    }

    std::shared_ptr<ShapeView> line_;
};
} // namespace

std::vector<GallerySection> shapesDemoSections() {
    const auto paint = [](const Color &from, const Color &to) {
        return ShapeView::Paint(Gradient::linear(Gradient::evenly({from, to})));
    };
    const auto shapes = row(
        {ShapeView::create(Shape::roundedRectangle(18), paint(Color::systemTeal(), Color::systemBlue())),
         ShapeView::create(Shape::circle(), paint(Color::systemYellow(), Color::systemOrange())),
         ShapeView::create(Shape::capsule(), paint(Color::systemPink(), Color::systemRed())),
         ShapeView::create(Shape::ellipse(), paint(Color::systemPurple(), Color::systemIndigo())),
         ShapeView::create(star(5, 0.45), paint(Color::systemGreen(), Color::systemTeal()))}
    );

    // A ring that a slider closes.
    const auto ring = [](const std::vector<Color> &colors, double width) {
        auto view = ShapeView::create(Shape::circle(), std::nullopt);
        StrokeStyle style;
        style.lineWidth = width;
        style.lineCap = lightmorph::path::LineCap::Round;
        style.isInside = true;
        view->setStrokeStyle(style);
        view->setStroke(
            colors.size() > 1 ? ShapeView::Paint(Gradient::angular(Gradient::evenly(colors), 0, 2 * pi))
                              : ShapeView::Paint(colors.front())
        );
        return view;
    };
    const auto track = ring({Color::systemPink().withAlphaComponent(0.2)}, 22);
    const auto progress = ring({Color::systemPink(), Color::systemOrange()}, 22);
    progress->setTrim(0, 0.7);
    const auto rings = std::make_shared<Overlay>();
    rings->addSubview(track);
    rings->addSubview(progress);
    progress->setTransform(lightmorph::Transform3D::rotation(-pi / 2, 0, 0, 1));
    auto slider = std::make_shared<Slider>();
    slider->setValue(0.7f);
    slider->addAction(
        [progress](const std::shared_ptr<Control> &sender) {
            progress->setTrim(0, std::static_pointer_cast<Slider>(sender)->value());
        },
        ControlEvent::ValueChanged
    );

    const auto ants = std::make_shared<Ants>();
    ants->create();

    const auto morph = ShapeView::create(star(6, 0.45), paint(Color::systemYellow(), Color::systemOrange()));
    const auto round =
        ShapeView::create(Shape::roundedRectangle(0), paint(Color::systemTeal(), Color::systemBlue()));
    const auto changed = std::make_shared<bool>(false);
    const auto change = [morph, round, paint, changed] {
        *changed = !*changed;
        const bool on = *changed;
        View::animateSpring(
            0.6,
            0.35,
            0,
            0,
            {},
            [&] {
                morph->setShape(star(6, on ? 0.85 : 0.45));
                morph->setFill(
                    on ? paint(Color::systemPink(), Color::systemPurple())
                       : paint(Color::systemYellow(), Color::systemOrange())
                );
                round->setShape(Shape::roundedRectangle(on ? 60 : 0));
            },
            {}
        );
    };

    const auto rainbow = Gradient::evenly(
        {Color::systemRed(),
         Color::systemYellow(),
         Color::systemGreen(),
         Color::systemTeal(),
         Color::systemBlue(),
         Color::systemPurple(),
         Color::systemRed()}
    );
    const auto two = Gradient::evenly({Color::systemYellow(), Color::systemPink()});
    const auto gradients = row(
        {GradientView::create(Gradient::linear(two, {0, 0}, {1, 1})),
         GradientView::create(Gradient::radial(two, 0, 60)),
         GradientView::create(Gradient::elliptical(two)),
         GradientView::create(Gradient::angular(rainbow))}
    );
    return {
        {"Shapes",
         {GalleryRow::card(shapes, 130)},
         "Smooth corners, circles, capsules, ellipses and outlines of your own."},
        {"Trim",
         {GalleryRow::card(rings, 190), GalleryRow::card(row({slider}), 60)},
         "The part of an outline that shows, with an angular gradient along it."},
        {"Dashes", {GalleryRow::card(ants, 120)}, "The line stays inside the outline."},
        {"Animation",
         {GalleryRow::card(row({morph, round}), 170), GalleryRow::action("Change", change)},
         "Corners, colors and the numbers of a shape move with the spring."},
        {"Gradients", {GalleryRow::card(gradients, 140)}, "Linear, radial, elliptical and angular."}
    };
}
