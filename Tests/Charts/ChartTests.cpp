//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Animation/ViewAnimation/ViewAnimation.h"
#include "Morphglass/Charts/Chart.h"
#include "Scene/ShapeLayer.h"
#include "Source/Charts/Internal/ChartPlot.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include <algorithm>
#include <cmath>

using namespace morphglass;
using namespace morphglass::detail;
using morphglass::testing::ComponentScene;
using morphglass::testing::require;

namespace {
bool near(double a, double b, double by = 0.01) {
    return std::abs(a - b) <= by;
}

std::vector<ChartMark> bars(std::vector<double> amounts) {
    std::vector<ChartMark> marks;
    for (size_t index = 0; index < amounts.size(); ++index) {
        marks.push_back(
            {.x = {"Kind", std::string(1, static_cast<char>('A' + index))}, .y = {"Amount", amounts[index]}}
        );
    }
    return marks;
}

size_t numbersOf(const ChartItem &item) {
    // Its own, its opacity and its color.
    return item.numbers.size() + 5;
}

// The numbers that a drawing has right now, by its key, with its opacity at the end.
std::vector<double> drawn(const ChartPlot &plot, std::string_view key) {
    auto data = plot.animatableData().begin();
    for (const auto &item : plot.items()) {
        if (item.key == key) {
            return {data, data + static_cast<std::ptrdiff_t>(item.numbers.size()) + 1};
        }
        data += static_cast<std::ptrdiff_t>(numbersOf(item));
    }
    return {};
}

size_t countOf(const ChartPlot &plot, std::string_view part) {
    return static_cast<size_t>(std::ranges::count_if(plot.items(), [&](const auto &item) {
        return item.key.find(part) != std::string::npos;
    }));
}

struct Shown {
    ComponentScene scene{{400, 300}};
    std::shared_ptr<Chart> chart;

    explicit Shown(std::vector<ChartMark> marks) : chart(Chart::create(std::move(marks))) {
        scene.root->view()->addSubview(chart);
        chart->setFrame({20, 20, 360, 200});
        scene.advance();
    }

    std::shared_ptr<ChartPlot> plot() const {
        return std::dynamic_pointer_cast<ChartPlot>(chart->subviews().front());
    }
};

void changes() {
    Shown shown(bars({40, 100}));
    const auto before = drawn(*shown.plot(), "0#0");
    require(before.size() == 6 && before.back() == 1, "Every bar is drawn");
    View::animate(1, [&] { shown.chart->setMarks(bars({80, 100, 50})); });
    shown.scene.advance(0.5);
    const auto middle = drawn(*shown.plot(), "0#0");
    const auto added = drawn(*shown.plot(), "0#2");
    shown.scene.advance(1);
    const auto after = drawn(*shown.plot(), "0#0");
    require(before[3] < middle[3] && middle[3] < after[3], "A bar grows from what it was");
    require(before[2] > middle[2] && middle[2] > after[2], "And makes room for the new one");
    const auto still = drawn(*shown.plot(), "0#2");
    require(added.back() > 0 && added.back() < 1 && still.back() == 1, "Which appears little by little");
    require(near(added[0], still[0]) && near(added[3], still[3]), "In its place");

    View::animate(1, [&] { shown.chart->setMarks(bars({80, 100})); });
    shown.scene.advance(0.5);
    const auto leaving = drawn(*shown.plot(), "0#2");
    require(leaving.back() > 0 && leaving.back() < 1, "One that goes disappears little by little");
    require(near(leaving[0], still[0]), "Where it was");
    shown.scene.advance(1);
    require(drawn(*shown.plot(), "0#2").back() == 0, "And nothing of it stays");
    shown.chart->setMarks(bars({80, 100}));
    shown.scene.advance();
    require(drawn(*shown.plot(), "0#2").empty(), "Nor is it kept");
}

void drawsNoBarOfNothing() {
    // Its box, and not a mark around the line of the axis.
    Shown shown(bars({40, 0, 70}));
    int tall = 0;
    for (const auto &layer : shown.plot()->subviews().front()->layer()->sublayers()) {
        tall += layer->backgroundColor().alpha > 0 && layer->bounds().size.height > 0.5;
    }
    require(tall == 2, "A bar of nothing shows");
}

void drawsInPlainLayers() {
    // Those of the marks have the color of the marks.
    const auto layers = [](const Shown &shown) {
        std::pair<int, int> count;
        for (const auto &layer : shown.plot()->subviews().front()->layer()->sublayers()) {
            const auto path = std::dynamic_pointer_cast<lightmorph::ShapeLayer>(layer);
            count.first += !path && layer->backgroundColor().alpha > 0;
            count.second += path && path->fills();
        }
        return count;
    };
    Shown shown(bars({40, 100, 70}));
    require(layers(shown) == std::pair(3, 0), "A bar is not a plain layer");
    auto wide = bars({40, 100, 70});
    for (auto &mark : wide) {
        mark.width = MarkDimension::ratio(1);
    }
    shown.chart->setMarks(wide);
    shown.scene.advance();
    require(layers(shown) == std::pair(0, 1), "What is behind shows between bars that touch");
    for (auto &mark : wide) {
        mark.kind = ChartMarkKind::Point;
    }
    shown.chart->setMarks(wide);
    shown.scene.advance();
    require(layers(shown) == std::pair(3, 0), "A round point is not a plain layer");
}

void selects() {
    Shown shown(bars({40, 100}));
    std::vector<std::string> told;
    shown.chart->setXSelectionHandler([&](const Plottable &value) {
        told.push_back(value.category() ? *value.category() : "");
    });
    const auto hover = [](Shown &shown, lightmorph::Point place, bool exited = false) {
        shown.scene.scene->dispatchHover({place, exited});
        shown.scene.advance(0.1);
    };
    hover(shown, {60, 100});
    hover(shown, {70, 100});
    hover(shown, {300, 100});
    hover(shown, {300, 100}, true);
    require(
        told == std::vector<std::string>{"A", "B", ""}, "The pointer tells each category once, and its end"
    );

    // A button of the mouse that is down chooses nothing, and a finger that stays does.
    const auto hold = [](Shown &shown, PointerKind kind) {
        auto &scene = shown.scene;
        const auto send = [&](PointerPhase phase, lightmorph::Point place) {
            morphglass::testing::sendTouch(scene.scene, {7, phase, place, scene.time, kind});
        };
        send(PointerPhase::Began, {60, 100});
        scene.advance(0.8);
        send(PointerPhase::Moved, {300, 100});
        scene.advance(0.1);
        send(PointerPhase::Ended, {300, 100});
        scene.advance(0.1);
    };
    told.clear();
    hold(shown, PointerKind::Mouse);
    require(told.empty(), "A pressed mouse chooses");
    hold(shown, PointerKind::Touch);
    require(told == std::vector<std::string>{"A", "B", ""}, "A finger that stays does not choose");

    Shown pie(
        {{.kind = ChartMarkKind::Sector, .angle = {"Amount", 10}},
         {.kind = ChartMarkKind::Sector, .angle = {"Amount", 30}}}
    );
    std::optional<double> angle;
    pie.chart->setAngleSelectionHandler([&](std::optional<double> value) { angle = value; });
    // The middle of the chart is at 200, 120.
    hover(pie, {240, 80});
    require(angle && near(*angle, 5), "An eighth of a turn from the top is an eighth of the sum");
    hover(pie, {160, 160});
    require(angle && near(*angle, 25), "It goes clockwise");
}

void scrolls() {
    std::vector<ChartMark> marks;
    for (int day = 0; day < 60; ++day) {
        marks.push_back({.x = {"Day", day}, .y = {"Amount", 10 + day % 7}});
    }
    Shown shown(std::move(marks));
    require(shown.chart->subviews().size() == 1, "A chart that shows it all does not scroll");
    shown.chart->setXScale({.domain = {0, 60}});
    shown.chart->setXVisibleDomain(10);
    shown.chart->setXScrollAlignment(10);
    shown.scene.advance();
    const auto scroll = std::dynamic_pointer_cast<ScrollView>(shown.chart->subviews().back());
    require(scroll != nullptr, "One that shows a part does");
    const double page = scroll->bounds().size.width;
    require(near(scroll->contentSize().width, page * 6), "As long as its domain");
    require(near(shown.chart->plotFrame().size.width, page * 6), "And so is its plot");
    std::optional<double> position;
    shown.chart->setScrollPositionHandler([&](const Plottable &value) { position = *value.number(); });
    shown.chart->setXScrollPosition(20);
    shown.scene.advance();
    require(
        near(scroll->contentOffset().x, page * 2) && position && near(*position, 20), "It goes to a value"
    );
    scroll->setContentOffset({page * 2.4, 0});
    lightmorph::Point target{page * 2.4, 0};
    scroll->delegate()->scrollViewWillEndDragging(*scroll, {}, target);
    require(near(target.x, page * 2), "And stops at a multiple");
    target = {page * 2.6, 0};
    scroll->delegate()->scrollViewWillEndDragging(*scroll, {}, target);
    require(near(target.x, page * 3), "The nearest one");
    shown.chart->setXVisibleDomain({});
    shown.scene.advance();
    require(shown.chart->subviews().size() == 1, "Without a part, the scroll view goes");
}

void functions() {
    Shown shown({{.kind = ChartMarkKind::Line, .function = [](double x) { return 1 / x; }}});
    shown.chart->setXScale({.domain = {-4, 4}});
    shown.chart->setYScale({.domain = {-4, 4}});
    shown.scene.advance();
    require(countOf(*shown.plot(), " part ") == 2, "A line does not cross where the function does not");
    require(near(*shown.chart->positionForX(0), shown.chart->plotFrame().size.width / 2), "Zero is halfway");
    require(near(*shown.chart->valueAtX(*shown.chart->positionForX(3)).number(), 3), "A place has its value");
}

void annotates() {

    struct Fixed final : View {
        lightmorph::Size sizeThatFits(lightmorph::Size) const override {
            return {120, 20};
        }
    };

    const auto wide = std::make_shared<Fixed>();
    auto marks = bars({40, 100});
    marks.front().annotations = {{.content = wide, .overflowX = AnnotationOverflow::FitToPlot}};
    marks.push_back(
        {.kind = ChartMarkKind::Point,
         .x = {"Kind", "A"},
         .y = {"Amount", 10},
         .foregroundStyleBy = {"Type", "One"}}
    );
    Shown shown(std::move(marks));
    const auto plot = shown.chart->plotFrame();
    require(
        wide->superview() == shown.chart && wide->frame().origin.x >= plot.origin.x, "It stays in the plot"
    );
    require(
        countOf(*shown.plot(), "legend ") == 2, "A style by a value has a symbol and a name in the legend"
    );
    const auto legend = std::make_shared<Fixed>();
    shown.chart->setLegend({.position = AnnotationPosition::Top, .content = legend});
    shown.scene.advance();
    require(
        countOf(*shown.plot(), "legend ") == 0 && legend->superview() == shown.chart, "Or a view instead"
    );
    require(shown.chart->plotFrame().origin.y >= 20, "Above the plot");
    shown.chart->setLegend({.isHidden = true});
    shown.chart->setMarks(bars({40, 100}));
    shown.scene.advance();
    require(!legend->superview() && !wide->superview(), "What the chart does not show leaves it");
    const auto elements = shown.chart->accessibilityElements();
    require(
        elements.size() == 2 && elements[0].label == "A" && elements[0].value == "40" &&
            elements[1].frame.size.height > elements[0].frame.size.height,
        "A reader has every bar, its name and its value"
    );
}

const ChartItem *itemOf(const Shown &shown, std::string_view key) {
    const auto &items = shown.plot()->items();
    const auto found = std::ranges::find(items, key, &ChartItem::key);
    return found == items.end() ? nullptr : &*found;
}

void marksAxes() {
    Shown shown(bars({40, 93}));
    require(near(*shown.chart->positionForY(100), 0), "The scale goes up to a round value");
    const auto written = std::make_shared<Label>();
    written->setText("93");
    auto marks = bars({40, 93});
    marks.back().annotations = {{.content = written}};
    shown.chart->setMarks(marks);
    shown.scene.advance();
    require(near(*shown.chart->positionForY(150), 0), "And to the next one for what is over a bar");
    shown.chart->setMarks(bars({40, 93}));
    shown.chart->setYAxis(std::vector<AxisMarks>{});
    shown.scene.advance();
    require(near(*shown.chart->positionForY(93), 0), "Without marks it ends where the values do");
    require(countOf(*shown.plot(), "y0") == 0, "And has no lines");

    // Rows have their names in them, and the bars under those.
    shown.chart->setYAxis({});
    shown.chart->setMarks(
        {{.x = {"Amount", 40}, .y = {"Kind", "A"}}, {.x = {"Amount", 93}, .y = {"Kind", "B"}}}
    );
    shown.scene.advance();
    const auto plot = shown.chart->plotFrame();
    require(near(plot.size.width, 360), "Names in the plot take nothing of its width");
    const auto *name = itemOf(shown, "y0 label B");
    require(name && name->numbers[0] < plot.origin.x + 20, "A name is where its row starts");
    require(name->numbers[1] > plot.size.height / 2, "In its own row");

    shown.chart->setMarks({{.x = {"Kind", "A"}, .y = {"Count", 1}}});
    shown.scene.advance();
    require(countOf(*shown.plot(), "y0 label ") == 2, "What counts things has no halves");
    shown.chart->setMarks({{.x = {"Kind", "A"}, .y = {"Count", 1.0}}});
    shown.scene.advance();
    require(countOf(*shown.plot(), "y0 label ") == 3, "What measures them does");
}

void showsLegends() {
    std::vector<ChartMark> marks;
    for (int index = 0; index < 8; ++index) {
        marks.push_back(
            {.x = {"Kind", "A"},
             .y = {"Amount", 10},
             .foregroundStyleBy = {"Type", "Some type " + std::to_string(index)}}
        );
    }
    Shown shown(std::move(marks));
    const auto place = [&](int index) {
        const auto *item = itemOf(shown, "legend symbol Some type " + std::to_string(index));
        require(item, "Every value is in the legend");
        return lightmorph::Point{item->numbers[0], item->numbers[1]};
    };
    require(near(place(0).y, place(1).y) && place(0).x < place(1).x, "Its values go in a row");
    int columns = 1;
    while (columns < 8 && near(place(columns).y, place(0).y)) {
        ++columns;
    }
    require(columns > 2 && columns < 8, "Those that do not fit go to another");
    require(near(place(columns).x, place(0).x) && place(columns).y > place(0).y, "Under the first ones");

    shown.chart->setMarks(
        {{.x = {"Kind", "A"}, .y = {"Amount", 34}, .foregroundStyleBy = {"Amount", 34}},
         {.x = {"Kind", "B"}, .y = {"Amount", 93}, .foregroundStyleBy = {"Amount", 93}}}
    );
    shown.scene.advance();
    require(countOf(*shown.plot(), "legend value ") >= 3, "Numbers have a scale instead");
    require(itemOf(shown, "legend scale") != nullptr, "With the colors in between");
    shown.chart->setLegend({.position = AnnotationPosition::Overlay, .alignment = lightmorph::Point{1, 0}});
    shown.scene.advance();
    const auto *scale = itemOf(shown, "legend scale");
    const auto plot = shown.chart->plotFrame();
    require(
        scale && scale->numbers[1] > plot.origin.y &&
            scale->numbers[0] + scale->numbers[2] < plot.origin.x + plot.size.width,
        "One over the plot stays in it"
    );
}
} // namespace

int main() {
    marksAxes();
    showsLegends();
    changes();
    drawsNoBarOfNothing();
    drawsInPlainLayers();
    selects();
    scrolls();
    functions();
    annotates();
}
