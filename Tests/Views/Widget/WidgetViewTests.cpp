//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Morphglass/Views/Widget/WidgetView.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Tests/Support/ComponentScene.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;
using namespace std::chrono_literals;

// What was asked for and shown.
struct Record {
    std::vector<WidgetContext> asked;
    std::vector<std::string> shown;
};

WidgetEntry entry(const std::shared_ptr<Record> &record, WidgetEntry::Date date, std::string name) {
    return {date, [record, name = std::move(name)](const WidgetContext &) {
                record->shown.push_back(name);
                return std::make_shared<View>();
            }};
}

void hasAppleSizes() {
    const auto is = [](WidgetFamily family, double width, double height) {
        const auto size = sizeOfWidget(family);
        return size.width == width && size.height == height;
    };
    require(
        is(WidgetFamily::Small, 164, 164) && is(WidgetFamily::Medium, 344, 164) &&
            is(WidgetFamily::Large, 344, 344) && is(WidgetFamily::ExtraLarge, 704, 344) &&
            is(WidgetFamily::ExtraLargePortrait, 344, 704),
        "The sizes are not those of a Mac"
    );
    const auto record = std::make_shared<Record>();
    Widget widget;
    widget.timeline = [&](const WidgetContext &context, const auto &answer) {
        record->asked.push_back(context);
        answer({.entries = {entry(record, {}, "only")}, .reloads = false});
    };
    const auto view = WidgetView::create(widget, WidgetFamily::Medium);
    require(record->asked.back().size == lightmorph::Size(308, 128), "The margins are not those of a Mac");
    view->layoutIfNeeded();
    require(view->contentView()->frame().origin.x == 18, "The content is not between the margins");
    view->setFamily(WidgetFamily::Small);
    require(record->asked.back().size == lightmorph::Size(128, 128), "Another size does not ask again");
    widget.hasMargins = false;
    const auto full = WidgetView::create(widget, WidgetFamily::Small);
    require(record->asked.back().size == lightmorph::Size(164, 164), "It keeps margins that it has not");
    widget.hasGlass = true;
    ComponentScene scene;
    const auto clear = WidgetView::create(widget, WidgetFamily::Small);
    scene.root->view()->addSubview(clear);
    const auto glass = std::dynamic_pointer_cast<VisualEffectView>(clear->subviews().front());
    require(glass && glass->effect() && glass->alpha() == 1, "It has no glass");
    clear->setRenderingMode(WidgetRenderingMode::Accented);
    scene.advance(1);
    require(glass->alpha() == 0, "Its glass is over that of a widget that steps back");
}

void followsItsTimeline() {
    ComponentScene scene;
    const auto record = std::make_shared<Record>();
    const auto start = std::chrono::system_clock::now();
    Widget widget;
    std::function<void(WidgetTimeline)> answer;
    widget.timeline = [&](const WidgetContext &context, auto callback) {
        record->asked.push_back(context);
        answer = std::move(callback);
    };
    const auto view = WidgetView::create(widget, WidgetFamily::Small);
    scene.root->view()->addSubview(view);
    require(!view->contentView(), "It shows something before there is an entry");
    answer(
        {.entries = {
             entry(record, start + 20s, "third"),
             entry(record, start - 5s, "first"),
             entry(record, start + 10s, "second")
         }}
    );
    require(record->shown == std::vector<std::string>{"first"}, "It does not show the entry of now");
    scene.advance(5);
    require(record->shown.size() == 1, "It changes before its date");
    require(!scene.window->hasPendingAnimations(), "It asks for frames between two dates");
    scene.advance(6);
    require(record->shown.back() == "second" && record->asked.size() == 1, "It does not follow the dates");
    scene.advance(10);
    require(record->shown.back() == "third", "It does not get to the last entry");
    scene.advance(2);
    require(record->asked.size() == 2, "It does not ask for more at the end");

    // An answer that comes after another question is late.
    const auto late = answer;
    view->reload();
    late({.entries = {entry(record, start, "late")}});
    require(record->shown.back() == "third", "It takes a late answer");
    answer({.entries = {entry(record, start, "last")}, .reloads = false});
    require(record->shown.back() == "last", "It does not take the new timeline");
    const size_t asked = record->asked.size();
    scene.advance(5);
    require(record->asked.size() == asked, "It asks again although it should not");

    answer = {};
    view->reload();
    view->removeFromSuperview();
    answer({.entries = {entry(record, start, "away"), entry(record, start + 1h, "never")}});
    require(record->shown.back() == "away", "It does not change out of a window");
}

void stepsBack() {
    ComponentScene scene;
    std::vector<WidgetRenderingMode> modes;
    const auto background = std::make_shared<View>();
    Widget widget;
    widget.makeBackground = [&](const WidgetContext &) { return background; };
    widget.timeline = [&](const WidgetContext &, const auto &answer) {
        answer(
            {.entries =
                 {{{},
                   [&](const WidgetContext &context) {
                       modes.push_back(context.renderingMode);
                       const auto content = std::make_shared<View>();
                       for (int part = 0; part < 2; ++part) {
                           content->addSubview(std::make_shared<View>());
                       }
                       setWidgetAccentable(*content->subviews()[1], modes.size() > 2);
                       return content;
                   }}},
             .reloads = false}
        );
    };
    const auto view = WidgetView::create(widget, WidgetFamily::Small);
    scene.root->view()->addSubview(view);
    scene.advance();
    const auto full = view->contentView();
    view->setRenderingMode(WidgetRenderingMode::Accented);
    scene.advance(1);
    require(modes.back() == WidgetRenderingMode::Accented, "The content is not made for its mode");
    require(background->alpha() == 0 && !full->superview(), "It keeps its background or its old content");
    require(view->contentView()->layer()->filters().size() == 1, "Its content keeps its colors");
    view->setRenderingMode(WidgetRenderingMode::FullColor);
    scene.advance(1);
    require(background->alpha() == 1, "Its background does not come back");
    require(view->contentView()->layer()->filters().empty(), "Its content stays white");
    // With a brighter part each has its own white.
    view->setRenderingMode(WidgetRenderingMode::Accented);
    const auto parts = view->contentView();
    require(parts->layer()->filters().empty(), "The brighter part is as white as the rest");
    for (const auto &part : parts->subviews()) {
        require(part->layer()->filters().size() == 1, "A part keeps its colors");
    }
    view->setRenderingMode(WidgetRenderingMode::FullColor);
    for (const auto &part : parts->subviews()) {
        require(part->layer()->filters().empty(), "A part stays white");
    }
}
} // namespace

int main() {
    try {
        hasAppleSizes();
        followsItsTimeline();
        stepsBack();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
