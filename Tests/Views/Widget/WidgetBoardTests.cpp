//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Morphglass/Views/Widget/WidgetBoard.h"
#include "Morphglass/Views/NotificationList/NotificationList.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/Widget/WidgetView.h"
#include "Morphglass/Application/Window.h"
#include "Source/Menus/ContextMenu/Internal/ContextMenuView.h"
#include "Source/Views/Widget/WidgetBadge.h"
#include "Source/Views/Widget/WidgetGallery.h"
#include "Tests/Support/ComponentScene.h"
#include "Tests/Support/TestMediaPlayer.h"
#include "Morphglass/Text/Localization/Localization.h"
#include <algorithm>
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

struct Listener final : WidgetBoardDelegate {
    int changes = 0;
    int dismissed = 0;
    std::vector<std::string> selected;

    void widgetBoardDidDismissGallery(WidgetBoard &) override {
        ++dismissed;
    }

    void widgetBoardDidChange(WidgetBoard &) override {
        ++changes;
    }

    void widgetBoardDidSelect(WidgetBoard &, const WidgetPlacement &placement) override {
        selected.push_back(placement.identifier);
    }

    std::string dismissals;

    void widgetBoardWillDismissCenter(WidgetBoard &) override {
        dismissals += "will ";
    }

    void widgetBoardDidDismissCenter(WidgetBoard &) override {
        dismissals += "did ";
    }

    int closed = 0;

    void widgetBoardDidCloseIntroduction(WidgetBoard &) override {
        ++closed;
    }
};

Widget widget(std::string kind, int &asked) {
    Widget result;
    result.kind = std::move(kind);
    result.timeline = [&asked](const WidgetContext &, const auto &answer) {
        ++asked;
        answer(
            {.entries = {{{}, [](const WidgetContext &) { return std::make_shared<View>(); }}},
             .reloads = false}
        );
    };
    return result;
}

struct Fixture {
    ComponentScene scene{{1024, 768}};
    int clocks = 0;
    int notes = 0;
    std::shared_ptr<Listener> listener = std::make_shared<Listener>();
    std::shared_ptr<WidgetBoard> board = WidgetBoard::create(
        {widget("clock", clocks), widget("note", notes)},
        {{"a", "clock", WidgetFamily::Small, {16, 16}},
         {"b", "note", WidgetFamily::Medium, {196, 16}},
         {"c", "gone", WidgetFamily::Small, {16, 196}}}
    );

    Fixture() {
        board->setDelegate(listener);
        scene.root->view()->addSubview(board);
        board->setFrame({0, 0, 1024, 768});
        scene.advance(0.1);
    }

    const WidgetPlacement &placement(const std::string &identifier) const {
        for (const auto &placement : board->placements()) {
            if (placement.identifier == identifier) {
                return placement;
            }
        }
        throw std::runtime_error(identifier + " is not on the board");
    }

    bool isAt(const std::string &identifier, double x, double y) const {
        return placement(identifier).origin == lightmorph::Point(x, y);
    }

    void drag(lightmorph::Point from, lightmorph::Point to) {
        scene.send(PointerPhase::Began, from);
        for (int step = 1; step <= 10; ++step) {
            scene.advance(0.02);
            const double part = step / 10.0;
            scene.send(PointerPhase::Moved, {std::lerp(from.x, to.x, part), std::lerp(from.y, to.y, part)});
        }
        scene.send(PointerPhase::Ended, to);
        scene.advance(0.5);
    }
};

void showsWhatItKnows() {
    Fixture f;
    require(f.board->viewOfWidget("a") && f.board->viewOfWidget("b"), "It does not show its widgets");
    require(!f.board->viewOfWidget("c"), "It shows a kind that it does not know");
    require(f.board->placements().size() == 3, "It forgets a kind that it does not know");
    require(f.board->pointInside({100, 100}), "A widget does not take the pointer");
    require(!f.board->pointInside({700, 500}), "The desktop takes the pointer");
    f.board->reloadWidgets("clock");
    require(f.clocks == 2 && f.notes == 1, "It does not reload one kind only");
}

void dragsThem() {
    Fixture f;
    // Near the place under the medium one.
    f.drag({100, 100}, {100 + 200, 100 + 150});
    require(f.isAt("a", 196, 196), "It does not go beside the others");
    require(f.listener->changes == 1, "Nobody is told of it");
    f.drag({280, 280}, {700, 600});
    require(f.isAt("a", 616, 516), "It does not stay where it is dropped");
    // Where a widget of an unknown kind is, there is no place.
    f.drag({700, 600}, {100, 280});
    require(!f.isAt("a", 16, 196), "It goes over a widget that is not shown");
    require(f.listener->selected.empty(), "A drag is a press");
    f.scene.tap({300, 60});
    require(f.listener->selected == std::vector<std::string>{"b"}, "A press does not open its app");
}

void leavesItsControlsToThem() {
    ComponentScene scene;
    int pressed = 0;
    Widget widget;
    widget.kind = "switch";
    widget.timeline = [&](const WidgetContext &, const auto &answer) {
        answer(
            {.entries =
                 {{{},
                   [&](const WidgetContext &) {
                       const auto control = std::make_shared<Control>();
                       control->addAction([&](const auto &) { ++pressed; }, ControlEvent::TouchUpInside);
                       return control;
                   }}},
             .reloads = false}
        );
    };
    const auto board = WidgetBoard::create({widget}, {{"a", "switch", WidgetFamily::Small, {16, 16}}});
    const auto listener = std::make_shared<Listener>();
    board->setDelegate(listener);
    scene.root->view()->addSubview(board);
    board->setFrame({0, 0, 400, 400});
    scene.advance();
    scene.tap({100, 100});
    require(pressed == 1 && listener->selected.empty(), "A control of a widget does not take its press");
    scene.tap({20, 100});
    require(pressed == 1 && listener->selected.size() == 1, "The margin of a widget does not open its app");
}

void addsAndRemovesThem() {
    Fixture f;
    const auto added = f.board->addWidget("note", WidgetFamily::Small, {600, 100});
    require(added && f.isAt(*added, 556, 16), "It does not go to the nearest free place");
    require(!f.board->addWidget("other", WidgetFamily::Small), "It adds a kind that it does not know");
    require(f.board->resizeWidget("a", WidgetFamily::Large), "There is room for a larger one");
    require(!f.isAt("a", 16, 16), "A larger one goes over others");
    require(f.listener->changes == 0, "The app is told of what it did");

    // The button that removes one.
    const auto corner = f.placement("b").origin;
    f.scene.tap({corner.x + 1, corner.y + 1});
    require(f.board->placements().size() == 4, "It has a button before it is edited");
    f.board->setEditing(true);
    f.scene.advance();
    f.scene.tap({corner.x - 2, corner.y + 4});
    require(!f.board->viewOfWidget("b") && f.listener->changes == 1, "The button does not remove it");
}

void showsItsGallery() {
    Fixture f;
    const auto asked = f.clocks;
    f.board->showGallery();
    f.scene.advance(2);
    require(f.board->showsGallery() && f.board->isEditing(), "The board is not edited with its gallery");
    require(f.clocks > asked, "The gallery does not show the clock");
    require(f.board->pointInside({512, 700}), "The gallery does not take the pointer");

    // The card that tells how to begin goes away for good.
    require(f.board->showsIntroduction(), "The gallery does not tell how to begin");
    f.scene.tap({126 + 241 + 18, 256 + 26});
    f.scene.advance(0.5);
    require(!f.board->showsIntroduction() && f.listener->closed == 1, "Its button does not close the card");

    // The first picture, in the first of two columns.
    const lightmorph::Point picture{126 + 241 + 128, 256 + 71 + 51};
    f.scene.tap(picture);
    f.scene.advance(0.5);
    require(f.board->placements().size() == 4 && f.listener->changes == 1, "A press does not add it");

    f.drag(picture, {600, 420});
    f.scene.advance(2);
    require(f.board->placements().size() == 5 && f.listener->changes == 2, "A drag does not add it");
    require(f.board->showsGallery(), "The gallery does not come back after a drag");

    KeyEvent escape;
    escape.key = Key::Escape;
    f.scene.scene->dispatchKey(escape);
    f.scene.advance(2);
    require(!f.board->showsGallery() && !f.board->isEditing(), "Escape does not end it");
    require(f.listener->dismissed == 1, "Its end is not told");
}

void makesRoomForADrag() {
    Fixture f;
    f.board->setShowsIntroduction(false);
    f.board->showGallery();
    f.scene.advance(2);
    std::shared_ptr<View> gallery;
    for (const auto &view : f.board->subviews()) {
        if (std::dynamic_pointer_cast<detail::widget::Gallery>(view)) {
            gallery = view;
        }
    }
    const auto hasSign = [&] {
        const auto views = f.board->viewOfWidget("a")->superview()->subviews();
        return std::ranges::any_of(views, [](const auto &view) {
            return std::dynamic_pointer_cast<detail::widget::Badge>(view) && !view->isHidden();
        });
    };
    require(gallery && hasSign(), "There is nothing to try");
    f.scene.send(PointerPhase::Began, {100, 100});
    f.scene.advance(0.02);
    f.scene.send(PointerPhase::Moved, {500, 200});
    f.scene.advance(0.1);
    require(gallery->alpha() == 1, "The gallery hides before the pointer is over it");
    require(!hasSign(), "What is dragged can be removed");
    f.scene.send(PointerPhase::Moved, {500, 400});
    f.scene.advance(0.1);
    require(gallery->alpha() == 0, "The gallery is over where it goes");
    f.scene.send(PointerPhase::Ended, {500, 400});
    f.scene.advance(2);
    require(gallery->alpha() == 1 && f.board->showsGallery(), "The gallery does not come back");
    require(hasSign(), "It cannot be removed any more");
}

void hasANotificationCenter() {
    Fixture f;
    f.board->setCenterWidgets(
        {{"n", "clock", WidgetFamily::Small, {}}, {"m", "note", WidgetFamily::Medium, {}}}
    );
    f.scene.advance(0.1);
    require(!f.board->pointInside({800, 600}), "It takes the pointer before it shows");
    f.board->showCenter();
    f.scene.advance(2);
    const auto frame = [&](const char *identifier) {
        return *f.board->viewOfWidget(identifier)->convertPointToView({}, f.board);
    };
    require(frame("n") == lightmorph::Point(664, 16), "Its first widget is not at the top of its column");
    require(frame("m") == lightmorph::Point(664, 196), "A wide widget is not below a small one");

    // Without editing, a drag on the desktop puts it away.
    f.drag({100, 100}, {100, 104});
    f.scene.advance(2);
    require(!f.board->showsCenter(), "It stays while a widget of the desktop is dragged");
    f.board->showCenter();
    f.board->setEditing(true);
    f.scene.advance(2);
    f.listener->changes = 0;

    // From the desktop to where there is none, which is after all, and back.
    f.drag({100, 100}, {900, 110});
    require(
        f.board->centerWidgets().size() == 3 && f.board->centerWidgets()[2].identifier == "a" &&
            f.board->placements().size() == 2,
        "A widget of the desktop does not go into it"
    );
    require(frame("a") == lightmorph::Point(664, 376), "It does not take its place");
    f.drag({750, 460}, {600, 600});
    require(f.board->centerWidgets().size() == 2 && f.board->placements().size() == 3, "It does not go back");
    require(f.isAt("a", 664 - 150, 376 + 140), "It does not stay under the pointer that takes it out");
    require(f.listener->changes == 2, "Nobody is told of both");

    f.board->setShowsIntroduction(false);
    f.board->showGallery();
    f.scene.advance(2);
    f.scene.tap({241 + 128, 256 + 71 + 51});
    f.scene.advance(1);
    require(f.board->centerWidgets().size() == 3, "The gallery does not add to it");
    f.board->dismissGallery();
    f.scene.advance(2);
    f.scene.tap({500, 700});
    f.scene.advance(2);
    require(!f.board->showsCenter(), "A press beside it does not dismiss it");
    require(!f.board->pointInside({700, 100}), "Its widgets stay");
}

void isOnlyANotificationCenter() {
    Fixture f;
    f.board->setPlacements({});
    f.board->setHasDesktop(false);
    f.board->setCenterWidgets({{"n", "clock", WidgetFamily::Small, {}}});
    f.board->showCenter();
    f.scene.advance(2);
    f.listener->changes = 0;
    f.drag({750, 100}, {300, 300});
    require(
        f.board->placements().empty() && f.board->centerWidgets().size() == 1 && f.listener->changes == 0,
        "A widget goes to a desktop that there is not"
    );
    f.board->dismissCenter();
    require(f.listener->dismissals == "will ", "Nobody is told that it goes: " + f.listener->dismissals);
    f.scene.advance(2);
    require(f.listener->dismissals == "will did ", "Nobody is told that it is gone");
}

void showsNotificationsOverItsWidgets() {
    Fixture f;
    f.board->setCenterWidgets({{"n", "clock", WidgetFamily::Small, {}}});
    f.board->notifications()->setItems({{.identifier = "one", .title = "One", .body = "A few words."}});
    f.board->showCenter();
    f.scene.advance(2);
    const auto top = [&] { return f.board->viewOfWidget("n")->convertPointToView({}, f.board)->y; };
    // A card, a gap, the button that removes it and another gap.
    require(near(top(), 16 + 58 + 16 + 20 + 10), "The widgets do not go under the notifications");
    f.drag({700, 200}, {900, 200});
    require(f.board->centerWidgets().size() == 1 && near(top(), 120), "A drag in the column moves it wrong");
    f.board->setEditing(true);
    f.scene.advance(1);
    require(near(top(), 16), "They stay while the center is edited");
    f.board->setEditing(false);
    f.scene.advance(1);
    f.board->notifications()->removeItems({"one"});
    f.scene.advance(1);
    require(near(top(), 16), "The widgets do not go up when there are none");

    // The round button is beside "Edit Widgets", and has a menu that removes them all.
    f.board->setCenterWidgets({});
    f.board->notifications()->setItems({{.identifier = "one", .title = "One", .body = "A few words."}});
    f.scene.advance(1);
    const auto clear = f.scene.root->view()->hitTest({884, 16 + 58 + 16 + 12});
    require(
        clear && clear->accessibilityLabel() == "Clear Notifications…", "There is no button that removes them"
    );
    f.scene.tap({884, 16 + 58 + 16 + 12});
    f.scene.advance(1);
    const auto menu =
        std::dynamic_pointer_cast<detail::contextMenu::ContextMenuView>(f.board->window()->subviews().back());
    require(menu && menu->accessibilityElements().size() == 1, "It has no menu");
    const auto item = menu->accessibilityElements()[0].frame;
    require(item.origin.y > 16 + 58 + 16 + 24, "The menu is not under its button");
    f.scene.tap({item.origin.x + item.size.width / 2, item.origin.y + item.size.height / 2});
    f.scene.advance(1);
    require(f.board->notifications()->items().empty(), "Its menu does not remove them");
    const auto gone = f.scene.root->view()->hitTest({884, 16 + 58 + 16 + 12});
    require(gone != clear, "The button stays when there are none");
}

void scrollsItsCenter() {
    Fixture f;
    f.board->setCenterWidgets(
        {{"n", "clock", WidgetFamily::Large, {}},
         {"m", "note", WidgetFamily::Large, {}},
         {"o", "note", WidgetFamily::Medium, {}}}
    );
    f.board->showCenter();
    f.scene.advance(2);
    const auto top = [&](const char *identifier) {
        return f.board->viewOfWidget(identifier)->convertPointToView({}, f.board)->y;
    };
    for (const auto phase : {InputPhase::Began, InputPhase::Changed, InputPhase::Ended}) {
        ScrollFrame frame;
        frame.timestamp = f.scene.time;
        frame.location = {800, 300};
        frame.delta = {0, phase == InputPhase::Changed ? -2000.0 : 0};
        frame.phase = phase;
        f.scene.scene->dispatchScroll(frame);
        f.scene.advance(0.02);
    }
    f.scene.advance(3);
    // The last one, the gap and the two buttons end at the edge.
    require(near(top("o"), 768 - 24 - 16 - 164, 1), "It does not scroll to its end");
    // What is taken from it stays under the pointer.
    f.drag({800, 600}, {400, 600});
    require(f.board->placements().size() == 4 && f.isAt("o", 264, 564), "It jumps as it leaves the column");
}

void configuresOne() {
    ComponentScene scene{{1024, 768}};
    std::vector<std::string> asked;
    std::string configured;
    Widget widget;
    widget.kind = "city";
    widget.timeline = [&](const WidgetContext &context, const auto &answer) {
        asked.push_back(context.identifier);
        answer({.reloads = false});
    };
    widget.makeConfiguration = [&](const std::string &identifier) {
        configured = identifier;
        return std::make_shared<View>();
    };
    const auto board = WidgetBoard::create(
        {widget},
        {{"a", "city", WidgetFamily::Small, {16, 16}}, {"b", "city", WidgetFamily::Small, {844, 16}}}
    );
    scene.root->view()->addSubview(board);
    board->setFrame({0, 0, 1024, 768});
    scene.advance();
    board->configureWidget("b");
    scene.advance(1);
    require(configured == "b", "It configures another");
    require(board->pointInside({680, 340}), "The panel is not kept inside the board");
    asked.clear();
    // Done.
    scene.tap({1024 - 16 - 344 + 289, 32 + 28});
    scene.advance(1);
    require(asked == std::vector<std::string>{"b"}, "Its timeline is not asked for again");
    require(!board->pointInside({680, 340}), "The panel does not close");
}

void takesOtherKinds() {
    Fixture f;
    const auto before = f.board->placements();
    f.board->setWidgets({widget("clock", f.clocks)});
    f.scene.advance(1);
    require(!f.board->viewOfWidget("b") && f.board->viewOfWidget("a"), "One of a kind that is gone stays");
    require(f.board->placements() == before, "One of a kind that is gone loses its place");
    f.board->setWidgets({widget("clock", f.clocks), widget("note", f.notes)});
    f.scene.advance(1);
    require(f.board->viewOfWidget("b") != nullptr, "One of a kind that comes back is not shown");
}

// As in Spanish, where the title of the card takes two lines.
void keepsTheTextsOfItsCardApart() {
    Fixture f;
    Localization::setLanguage("es");
    f.board->showGallery();
    f.scene.advance(1);
    const std::vector<std::string> texts{Localization::text("Widgets on Desktop"), Localization::text(
        "Drag a widget from this gallery to any place of the desktop, or press it to add it beside the "
        "others."
    )};
    std::vector<lightmorph::Rect> frames;
    for (const auto &label : all<Label>(f.board)) {
        if (std::ranges::find(texts, label->text()) != texts.end()) {
            frames.push_back(label->frame());
        }
    }
    Localization::setLanguage("en");
    require(
        frames.size() == 2 && frames[0].origin.y + frames[0].size.height <= frames[1].origin.y &&
            frames[1].origin.y + frames[1].size.height <= 160,
        "The title of the card is over its text, or this goes out of it"
    );
}
} // namespace

int main() {
    try {
        showsWhatItKnows();
        dragsThem();
        leavesItsControlsToThem();
        addsAndRemovesThem();
        showsItsGallery();
        makesRoomForADrag();
        hasANotificationCenter();
        isOnlyANotificationCenter();
        showsNotificationsOverItsWidgets();
        scrollsItsCenter();
        configuresOne();
        takesOtherKinds();
        keepsTheTextsOfItsCardApart();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
