//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Interactions/DragInteraction/DragInteraction.h"
#include "Morphglass/Interactions/DropInteraction/DropInteraction.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/TextField/TextField.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

struct Source final : DragInteractionDelegate {
    std::vector<DragItem> items{{.item = {.text = "Red"}, .localObject = 7}};
    std::vector<std::string> calls;
    bool moves = true;

    std::vector<DragItem> itemsForBeginningDrag(DragInteraction &, lightmorph::Point) override {
        return items;
    }

    bool allowsMoveOperation(DragInteraction &) override {
        return moves;
    }

    void willLiftItems(DragInteraction &, DragSession &) override {
        calls.push_back("lift");
    }

    void sessionWillBegin(DragInteraction &, DragSession &) override {
        calls.push_back("begin");
    }

    void sessionWillEnd(DragInteraction &interaction, DragSession &, DropOperation operation) override {
        calls.push_back("will end " + std::to_string(static_cast<int>(operation)));
        if (operation == DropOperation::Move) {
            interaction.view()->removeFromSuperview();
        }
    }

    void sessionDidEnd(DragInteraction &, DragSession &, DropOperation operation) override {
        calls.push_back("end " + std::to_string(static_cast<int>(operation)));
    }
};

struct Destination final : DropInteractionDelegate {
    DropOperation operation = DropOperation::Copy;
    bool accepts = true;
    std::vector<std::string> calls;
    std::vector<std::string> texts;
    std::vector<std::string> urls;
    lightmorph::Point location;

    bool canHandleSession(DropInteraction &, const DragSession &) override {
        return accepts;
    }

    void sessionDidEnter(DropInteraction &, const DragSession &) override {
        calls.push_back("enter");
    }

    DropOperation sessionDidUpdate(DropInteraction &interaction, const DragSession &session) override {
        location = session.locationInView(interaction.view()).value();
        return operation;
    }

    void sessionDidExit(DropInteraction &, const DragSession &) override {
        calls.push_back("exit");
    }

    void performDrop(DropInteraction &, const DragSession &session) override {
        calls.push_back("drop");
        for (const auto &item : session.items()) {
            texts.push_back(item.item.text);
            urls.push_back(item.item.url);
        }
    }

    // Where the item goes, with what shows it there.
    std::shared_ptr<View> arrival;

    std::optional<TargetedPreview>
    previewForDroppingItem(DropInteraction &, const DragItem &, const DragSession &) override {
        return arrival ? std::optional(TargetedPreview(arrival)) : std::nullopt;
    }

    void concludeDrop(DropInteraction &, const DragSession &) override {
        calls.push_back("conclude");
    }

    void sessionDidEnd(DropInteraction &, const DragSession &) override {
        calls.push_back("end");
    }
};

using Calls = std::vector<std::string>;

struct Stage : ComponentScene {
    std::shared_ptr<Source> source = std::make_shared<Source>();
    std::shared_ptr<Destination> destination = std::make_shared<Destination>();
    std::shared_ptr<DragInteraction> drag = std::make_shared<DragInteraction>(source);
    std::shared_ptr<View> chip = std::make_shared<View>();
    std::shared_ptr<View> well = std::make_shared<View>();

    Stage() {
        root->view()->addSubview(chip);
        chip->setFrame({20, 40, 100, 60});
        chip->addInteraction(drag);
        root->view()->addSubview(well);
        well->setFrame({100, 400, 200, 200});
        well->addInteraction(std::make_shared<DropInteraction>(destination));
        advance(0.1);
    }

    void lift() {
        send(PointerPhase::Began, {60, 70});
        advance(0.6);
    }

    std::shared_ptr<View> preview() const {
        const auto last = window->subviews().back();
        return last->layer()->name() == "DragPreview" ? last : nullptr;
    }
};

void lifting() {
    Stage stage;
    stage.lift();
    require(stage.source->calls == Calls{"lift"} && stage.preview(), "A long press does not lift the view");
    stage.send(PointerPhase::Moved, {64, 72});
    require(stage.source->calls == Calls{"lift"}, "The drag began without a movement");
    stage.send(PointerPhase::Ended, {64, 72});
    stage.advance(1);
    require(stage.source->calls == Calls{"lift", "end 0"}, "Letting go of the view does not end");
    require(!stage.preview() && !stage.drag->session(), "The lifted view stayed");

    stage.source->items.clear();
    stage.lift();
    require(!stage.preview(), "A drag without items lifted the view");
}

void dropping() {
    Stage stage;
    stage.lift();
    stage.send(PointerPhase::Moved, {80, 200});
    require(stage.source->calls == Calls{"lift", "begin"}, "A movement does not begin the drag");
    require(
        near(stage.preview()->transform().m41, 20) && near(stage.preview()->transform().m42, 130),
        "It does not follow"
    );
    stage.send(PointerPhase::Moved, {150, 450});
    require(stage.destination->calls == Calls{"enter"}, "The drag does not enter the well");
    require(
        near(stage.destination->location.x, 50) && near(stage.destination->location.y, 50),
        "The location is wrong"
    );
    stage.send(PointerPhase::Moved, {150, 300});
    require(stage.destination->calls == Calls{"enter", "exit"}, "The drag does not leave the well");
    stage.send(PointerPhase::Moved, {150, 450});
    stage.send(PointerPhase::Ended, {150, 450});
    require(stage.destination->texts == Calls{"Red"}, "The item was not dropped");
    require(stage.source->calls.back() == "will end 2", "The source does not learn of the copy");
    stage.advance(1);
    require(
        stage.destination->calls == Calls{"enter", "exit", "enter", "drop", "conclude", "end"},
        "The drop does not conclude"
    );
    require(stage.source->calls.back() == "end 2" && !stage.preview(), "The drag does not end");
}

// What is dropped turns into what appears in its place.
void turningIntoAnother() {
    Stage stage;
    const auto tile = std::make_shared<View>();
    tile->setFrame({10, 10, 20, 80});
    stage.well->addSubview(tile);
    stage.destination->arrival = tile;
    stage.lift();
    stage.send(PointerPhase::Moved, {150, 450});
    const auto dragged = stage.preview()->subviews().back();
    const size_t views = stage.preview()->subviews().size();
    stage.send(PointerPhase::Ended, {150, 450});
    const auto shown = stage.preview()->subviews();
    require(shown.size() == views + 1 && shown.back() == dragged, "It does not come from under it");
    const auto arriving = shown[shown.size() - 2];
    stage.advance(0.1);
    require(dragged->alpha() < 0.95 && arriving->alpha() == 1, "The one does not give way to the other");
    require(arriving->transform().m11 == arriving->transform().m22, "It is squeezed");
    stage.advance(1);
    require(!stage.preview(), "Something stays");
}

void moving() {
    Stage stage;
    stage.destination->operation = DropOperation::Move;
    stage.lift();
    stage.send(PointerPhase::Moved, {150, 450});
    stage.send(PointerPhase::Ended, {150, 450});
    stage.advance(1);
    require(stage.source->calls.back() == "end 3" && !stage.chip->window(), "The item does not move");
    require(!stage.preview(), "The preview of a removed view stayed");

    Stage copying;
    copying.source->moves = false;
    copying.destination->operation = DropOperation::Move;
    copying.lift();
    copying.send(PointerPhase::Moved, {150, 450});
    copying.send(PointerPhase::Ended, {150, 450});
    copying.advance(1);
    require(copying.source->calls.back() == "end 2", "What may not move was moved");
}

void goingBack() {
    Stage stage;
    stage.destination->operation = DropOperation::Forbidden;
    stage.lift();
    stage.send(PointerPhase::Moved, {150, 450});
    stage.send(PointerPhase::Ended, {150, 450});
    stage.advance(1);
    require(
        stage.destination->texts.empty() && stage.source->calls.back() == "end 0", "A forbidden drop was done"
    );
    require(stage.destination->calls == Calls{"enter", "exit", "end"}, "The well does not learn of the end");

    stage.destination->accepts = false;
    stage.destination->calls.clear();
    stage.lift();
    stage.send(PointerPhase::Moved, {150, 450});
    stage.send(PointerPhase::Cancelled, {150, 450});
    stage.advance(1);
    require(stage.destination->calls.empty(), "A drag that is not wanted entered");
    require(!stage.preview() && !stage.drag->session(), "A cancelled drag stayed");
}

void draggingWithAPointer() {
    Stage stage;
    const auto scroll = std::make_shared<ScrollView>();
    stage.root->view()->insertSubview(scroll, 0);
    scroll->setFrame({0, 0, 400, 300});
    scroll->setContentSize({400, 2000});
    scroll->addSubview(stage.chip);
    stage.advance(0.1);
    const auto send = [&](PointerPhase phase, lightmorph::Point point) {
        PointerEvent event;
        event.phase = phase;
        event.identifier = 1;
        event.timestamp = stage.time;
        event.location = point;
        event.kind = PointerKind::Mouse;
        sendTouch(stage.scene, event);
        stage.advance();
    };
    require(stage.scene->prefersPointerAt({60, 70}), "The mouse is a finger over what can be dragged");
    require(!stage.scene->prefersPointerAt({300, 250}), "The mouse is not a finger over the list");
    send(PointerPhase::Began, {60, 70});
    for (int step = 1; step <= 10; ++step) {
        send(PointerPhase::Moved, {60.0 + 9 * step, 70.0 + 38 * step});
    }
    require(stage.source->calls == Calls{"lift", "begin"}, "A pointer does not drag at once");
    require(scroll->contentOffset().y == 0, "The list scrolls with the drag");
    send(PointerPhase::Ended, {150, 450});
    require(stage.destination->texts == Calls{"Red"}, "The pointer does not drop");
}

void droppingFromAnotherApplication() {
    Stage stage;
    require(stage.scene->dispatchDrag({150, 300}) == DropOperation::Cancel, "Nothing is there");
    require(stage.scene->dispatchDrag({150, 450}) == DropOperation::Copy, "The well does not take it");
    require(
        stage.scene->dispatchDrop(
            {150, 450}, {{.item = {.url = "file:///tmp/a.png"}}, {.item = {.text = "Two"}}}
        ),
        "The files were not dropped"
    );
    require(stage.destination->urls == Calls{"file:///tmp/a.png", ""}, "The address is missing");
    require(
        stage.destination->calls == Calls{"enter", "drop", "conclude", "end"}, "The drop does not conclude"
    );
    stage.destination->calls.clear();
    stage.scene->dispatchDrag({150, 450});
    stage.scene->cancelDrag();
    require(stage.destination->calls == Calls{"enter", "exit", "end"}, "A drag that left does not end");
    require(!stage.scene->dispatchDrop({150, 300}, {{.item = {.text = "One"}}}), "Something took it");
}

void droppingText() {
    Stage stage;
    const auto field = std::make_shared<TextField>();
    field->setText("Hello world");
    stage.root->view()->addSubview(field);
    field->setFrame({20, 700, 300, 40});
    stage.source->items = {{.item = {.text = "Big "}}};
    stage.advance(0.1);
    stage.lift();
    stage.send(PointerPhase::Moved, {22, 720});
    require(field->isFirstResponder(), "The caret does not follow the drag");
    stage.send(PointerPhase::Ended, {22, 720});
    require(field->text() == "Big Hello world", "The text was not dropped");
    field->setEnabled(false);
    require(
        !stage.scene->dispatchDrop({22, 720}, {{.item = {.text = "No"}}}), "A disabled field takes a drop"
    );
}
} // namespace

int main() {
    try {
        lifting();
        dropping();
        turningIntoAnother();
        moving();
        goingBack();
        draggingWithAPointer();
        droppingFromAnotherApplication();
        droppingText();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
