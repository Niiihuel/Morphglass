//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Morphglass/Views/Dock/Dock.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Tests/Support/ComponentScene.h"
#include "Source/Views/Dock/DockMinimize.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Events/FocusSystem/FocusSystem.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include <functional>
#include <iostream>
#include <vector>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

struct Listener final : DockDelegate {
    std::vector<std::string> selected;
    std::vector<std::string> moved;
    std::vector<std::string> removed;
    std::vector<std::string> asked;
    std::vector<std::string> chosen;
    int resized = 0;
    int placed = 0;
    int dismissed = 0;
    bool hasRoom = true;

    void dockDidLayout(Dock &) override {
        ++placed;
    }

    void dockDidDismiss(Dock &) override {
        ++dismissed;
    }

    void dockDidChangeTileSize(Dock &) override {
        ++resized;
    }

    void dockDidSelectItem(Dock &, const DockItem &item) override {
        selected.push_back(item.identifier);
    }

    std::shared_ptr<Menu> dockMenuForItem(Dock &, const DockItem &item) override {
        asked.push_back(item.identifier);
        if (!hasRoom) {
            return nullptr;
        }
        return Menu::create({Action::create("Open", [](Action &) {})});
    }

    void dockDidMoveItem(Dock &, const DockItem &item) override {
        moved.push_back(item.identifier);
    }

    void dockDidSelectStackItem(Dock &, const DockItem &, const DockStackItem &item) override {
        chosen.push_back(item.identifier);
    }

    void dockDidRemoveItem(Dock &, const DockItem &item) override {
        removed.push_back(item.identifier);
    }
};

DockItem item(const std::string &name, bool fixed = false) {
    DockItem result;
    result.identifier = result.title = name;
    result.isFixed = fixed;
    return result;
}

// The screen and the items of Apple's pictures.
struct Fixture {
    ComponentScene scene{{1024, 768}};
    std::shared_ptr<Listener> listener = std::make_shared<Listener>();
    std::shared_ptr<Dock> dock = Dock::create(
        {item("finder", true),
         item("red"),
         item("green"),
         item("blue"),
         item("white"),
         item("black"),
         item("gray"),
         item("reference"),
         DockItem::separator("separator"),
         item("trash", true)}
    );

    Fixture() {
        dock->setDelegate(listener);
        scene.root->view()->addSubview(dock);
        dock->setFrame({0, 0, 1024, 768});
        scene.advance(0.1);
    }

    void hover(lightmorph::Point point) {
        HoverFrame frame;
        frame.timestamp = scene.time;
        frame.location = point;
        scene.scene->dispatchHover(frame);
        scene.advance();
    }

    lightmorph::Rect frame(const std::string &name) const {
        const auto found = dock->frameOfItem(name);
        require(found.has_value(), name + " is not in the Dock");
        return *found;
    }

    lightmorph::Point middle(const std::string &name) const {
        const auto rect = frame(name);
        return {rect.origin.x + rect.size.width / 2, rect.origin.y + rect.size.height / 2};
    }

    std::string order() const {
        std::string names;
        for (const auto &item : dock->items()) {
            names += item.identifier + " ";
        }
        return names;
    }

    std::shared_ptr<View> label() const {
        for (const auto &view : dock->subviews()) {
            if (view->layer()->name() == "DockLabel") {
                return view;
            }
        }
        throw std::runtime_error("There is no label");
    }
};

void restsWhereApples() {
    Fixture f;
    const auto glass = f.dock->glassFrame();
    require(
        near(glass.origin.x, 183, 0.5) && near(glass.size.width, 658.6, 0.7),
        "The glass is not as long as Apple's"
    );
    require(near(glass.origin.y, 679) && near(glass.size.height, 84), "The glass is not where Apple's is");
    const auto red = f.frame("red");
    require(near(red.size.width, 64) && near(red.origin.y, 689), "A picture is not where Apple's is");
    require(near(f.middle("red").x, 292.7), "A picture is not in its place");
    int pictures = 0;
    const std::function<void(const View &)> visit = [&](const View &view) {
        if (const auto *picture = dynamic_cast<const ImageView *>(&view)) {
            pictures += picture->layer()->minificationFilter() == lightmorph::ContentFilter::Trilinear;
        }
        for (const auto &each : view.subviews()) {
            visit(*each);
        }
    };
    visit(*f.dock);
    require(pictures == 10, "A large picture has jagged edges at rest");
}

void sidesMirror() {
    Fixture f;
    f.dock->setEdge(DockEdge::Left);
    f.scene.advance();
    require(near(f.dock->glassFrame().origin.x, 5), "It is not at the left");
    require(f.middle("green").y > f.middle("red").y, "Its items do not go down");
    f.dock->setEdge(DockEdge::Right);
    f.scene.advance();
    const auto glass = f.dock->glassFrame();
    require(near(glass.origin.x + glass.size.width, 1019), "It is not at the right");
}

void growsUnderThePointer() {
    Fixture f;
    f.dock->setMagnifiedSize(128);
    f.scene.advance();
    const auto point = f.middle("green");
    f.hover(point);
    f.scene.advance(0.05);
    const double part = f.frame("green").size.width;
    require(part > 64 && part < 128, "It grows at once");
    f.scene.advance(0.3);
    require(near(f.frame("green").size.width, 128, 0.1), "It does not grow to its size");
    require(near(f.middle("green").x, point.x, 0.1), "The one under the pointer moves");
    require(f.frame("red").size.width > f.frame("finder").size.width, "The near ones do not grow more");
    require(near(f.dock->glassFrame().size.height, 84), "The glass gets taller");
    f.hover({500, 100});
    f.scene.advance(0.3);
    require(near(f.frame("green").size.width, 64, 0.01), "It stays large");
}

void saysWhatIsUnderThePointer() {
    Fixture f;
    require(f.label()->isHidden(), "A label is there without a pointer");
    f.hover(f.middle("red"));
    f.scene.advance(0.4);
    const auto label = f.label();
    require(!label->isHidden() && near(label->alpha(), 1), "There is no label");
    const auto frame = label->frame();
    require(near(frame.origin.y, 644) && near(frame.size.height, 26), "The label is not where Apple's is");
    require(near(frame.origin.x + frame.size.width / 2, 292.7, 1), "The label is not over its item");
    f.hover({500, 100});
    f.scene.advance(0.4);
    require(label->isHidden(), "The label stays");
}

void selectsWithAPress() {
    Fixture f;
    f.scene.tap(f.middle("blue"));
    require(f.listener->selected == std::vector<std::string>{"blue"}, "A press selects nothing");
    f.scene.tap(f.middle("separator"));
    f.scene.tap({500, 300});
    require(f.listener->selected.size() == 1, "A separator or the desktop selects something");
    require(!f.dock->pointInside({500, 300}) && f.dock->pointInside({500, 766}), "It takes other points");
}

void waitsForRoomForAMenu() {
    Fixture f;
    const size_t views = f.scene.window->subviews().size();
    f.listener->hasRoom = false;
    f.dock->showMenu("red");
    require(f.scene.window->subviews().size() == views, "A menu opens without one");
    f.listener->hasRoom = true;
    const int placed = f.listener->placed;
    f.dock->showMenu("red");
    f.scene.advance(0.6);
    require(f.listener->asked.size() == 2 && f.scene.window->subviews().size() > views, "It does not open");
    require(f.listener->dismissed == 0, "It closes as it opens");
    f.scene.tap({500, 100});
    f.scene.advance(1);
    require(f.listener->dismissed == 1, "Nobody is told that it closes");
    f.dock->setTileSize(48);
    f.scene.advance();
    require(f.listener->placed > placed, "Nobody is told where its items are");
}

void movesWithADrag() {
    Fixture f;
    f.scene.drag(f.middle("red"), {f.middle("blue").x + 5, 721});
    f.scene.advance(0.6);
    require(f.order().starts_with("finder green blue red white"), "A drag does not move it: " + f.order());
    require(f.listener->moved == std::vector<std::string>{"red"}, "Nobody is told of it");
    require(near(f.middle("red").x, 428.7), "It does not go to its place");
    // Neither past what is fixed nor to the other side of a separator.
    f.scene.drag(f.middle("green"), {f.middle("finder").x - 20, 721});
    f.scene.advance(0.6);
    require(f.order().starts_with("finder green"), "It goes past a fixed one");
    f.scene.drag(f.middle("green"), {f.middle("trash").x, 721});
    f.scene.advance(0.6);
    require(f.order().starts_with("finder green blue red"), "It goes past a separator: " + f.order());
    f.scene.drag(f.middle("finder"), {400, 300});
    f.scene.advance(0.6);
    require(f.order().starts_with("finder "), "A fixed one leaves");
    require(f.listener->selected.empty(), "A drag selects");
}

void removesWithADrag() {
    Fixture f;
    const auto start = f.middle("red");
    f.scene.send(PointerPhase::Began, start);
    for (int step = 1; step <= 10; ++step) {
        f.scene.send(PointerPhase::Moved, {start.x, start.y - step * 30});
    }
    f.scene.advance(0.4);
    require(near(f.dock->glassFrame().size.width, 590.6, 0.7), "The room of what is out stays");
    require(f.dock->items().size() == 10, "It leaves before it is dropped");
    require(!f.label()->isHidden(), "Nothing says that it leaves");
    f.scene.send(PointerPhase::Ended, {start.x, start.y - 300});
    f.scene.advance(0.6);
    require(f.listener->removed == std::vector<std::string>{"red"}, "Nobody is told of it");
    require(!f.dock->frameOfItem("red") && f.dock->items().size() == 9, "It is still there");
    // Near the Dock it comes back.
    const auto green = f.middle("green");
    f.scene.drag(green, {green.x, 660});
    f.scene.advance(0.6);
    require(f.dock->items().size() == 9 && near(f.middle("green").x, green.x), "It does not come back");
}

void returnsFromAnotherSection() {
    Fixture f;
    const auto start = f.middle("green");
    const double width = f.dock->glassFrame().size.width;
    const double end = f.middle("separator").x;
    f.scene.send(PointerPhase::Began, start);
    for (int step = 1; step <= 10; ++step) {
        f.scene.send(PointerPhase::Moved, {start.x + (end - 3 - start.x) * step / 10, start.y});
    }
    f.scene.advance(0.4);
    require(near(f.dock->glassFrame().size.width, width, 0.7), "Its room closes before the separator");
    f.scene.send(PointerPhase::Moved, {end + 3, start.y});
    f.scene.advance(0.4);
    require(near(f.dock->glassFrame().size.width, width - 68, 0.7), "Its room stays past the separator");
    f.scene.send(PointerPhase::Ended, {end + 3, start.y});
    f.scene.advance(0.6);
    require(near(f.middle("green").x, start.x), "It does not go back to where it was");
    require(f.listener->moved.empty() && f.listener->removed.empty(), "It tells of a move that was not");
}

void keepsARecentItem() {
    Fixture f;
    const auto recent = [](const std::string &name) {
        auto result = item(name);
        result.isRunning = result.isRecent = true;
        return result;
    };
    auto running = item("blue");
    running.isRunning = true;
    f.dock->setItems(
        {item("finder", true),
         item("red"),
         running,
         DockItem::separator("first"),
         recent("white"),
         recent("black"),
         recent("gray"),
         DockItem::separator("separator"),
         item("trash", true)},
        false
    );
    f.scene.advance(0.5);
    const auto before = f.order();
    const double width = f.dock->glassFrame().size.width;
    const auto drag = [&](const std::string &name, lightmorph::Point end, bool opens) {
        const auto start = f.middle(name);
        f.scene.send(PointerPhase::Began, start);
        for (int step = 1; step <= 10; ++step) {
            f.scene.send(
                PointerPhase::Moved,
                {start.x + (end.x - start.x) * step / 10, start.y + (end.y - start.y) * step / 10}
            );
        }
        f.scene.advance(0.4);
        require(
            near(f.dock->glassFrame().size.width, opens ? width : width - 68, 0.7),
            "Its room is wrong: " + name
        );
        f.scene.send(PointerPhase::Ended, end);
        f.scene.advance(0.6);
    };
    // Neither to another place of its section nor out.
    drag("gray", f.middle("white"), false);
    drag("gray", {400, 300}, false);
    require(f.order() == before, "One that is not kept moves: " + f.order());
    require(f.listener->moved.empty() && f.listener->removed.empty(), "It tells of what was not");
    drag("gray", {f.middle("red").x + 40, 721}, true);
    require(
        f.order().starts_with("finder red gray blue first white black separator"),
        "It is not kept: " + f.order()
    );
    require(f.listener->moved == std::vector<std::string>{"gray"}, "Nobody is told that it is kept");
    require(!f.dock->items()[2].isRecent, "It is kept and recent");
    // One that is kept and runs stays until it ends.
    drag("blue", {400, 300}, false);
    require(f.order().starts_with("finder red gray blue first"), "One that runs leaves");
    require(f.listener->removed == std::vector<std::string>{"blue"}, "Nobody is told that it is not kept");
}

void resizesWithTheSeparator() {
    Fixture f;
    f.dock->setTileSize(48);
    f.scene.advance();
    const auto point = f.middle("separator");
    f.scene.send(PointerPhase::Began, point);
    f.scene.send(PointerPhase::Moved, {point.x, point.y - 10});
    require(near(f.dock->tileSize(), 62), "It does not grow as Apple's");
    f.scene.send(PointerPhase::Moved, {point.x, point.y + 20});
    require(near(f.dock->tileSize(), 32), "It does not shrink as Apple's");
    f.scene.send(PointerPhase::Moved, {point.x, 100});
    require(near(f.dock->tileSize(), 86), "It grows past the screen");
    f.scene.send(PointerPhase::Ended, {point.x, 100});
    require(f.listener->resized == 3, "Nobody is told of it");
}

void makesRoom() {
    Fixture f;
    auto items = f.dock->items();
    items.insert(items.begin() + 3, item("new"));
    f.dock->setItems(items);
    f.scene.advance(0.2);
    const double part = f.dock->glassFrame().size.width;
    require(part > 660 && part < 724, "A new one comes at once");
    f.scene.advance(0.5);
    require(near(f.dock->glassFrame().size.width, 726.6, 0.7), "A new one has no room");
    std::erase_if(items, [](const auto &item) { return item.identifier == "new"; });
    f.dock->setItems(items);
    require(!f.dock->frameOfItem("new"), "One that leaves is still an item");
    f.scene.advance(0.7);
    require(near(f.dock->glassFrame().size.width, 658.6, 0.7), "Its room stays");
}

void hides() {
    Fixture f;
    f.dock->setAutohides(true);
    f.scene.advance(0.5);
    require(f.dock->glassFrame().origin.y >= 768, "It stays");
    require(!f.dock->pointInside({500, 721}), "What is hidden takes the pointer");
    f.hover({60, 765});
    f.scene.advance(0.5);
    require(f.dock->glassFrame().origin.y >= 768, "It comes back before the edge");
    // At the edge, beside where it will be.
    f.hover({60, 767});
    f.scene.advance(0.1);
    require(f.dock->glassFrame().origin.y >= 768, "It does not wait");
    f.scene.advance(0.4);
    require(near(f.dock->glassFrame().origin.y, 679), "It does not come back");
    f.hover({61, 767});
    f.scene.advance(0.5);
    require(near(f.dock->glassFrame().origin.y, 679), "It leaves while the pointer is at the edge");
    f.hover({500, 675});
    f.scene.advance(0.5);
    require(near(f.dock->glassFrame().origin.y, 679), "It leaves right over its glass");
    f.hover({500, 300});
    f.scene.advance(0.5);
    require(f.dock->glassFrame().origin.y >= 768, "It does not leave again");
}

void takesTheKeyboard() {
    Fixture f;
    f.dock->setAutohides(true);
    f.scene.advance(0.5);
    const auto window = f.dock->window();
    const auto press = [&](Key key, std::string characters = {}) {
        f.scene.key(key, 0, std::move(characters));
    };
    window->focusSystem().focus(f.dock);
    f.scene.advance(0.5);
    require(f.dock->focusedItem() == "finder", "It does not start with its first item");
    require(near(f.dock->glassFrame().origin.y, 679), "It stays hidden with the keyboard in it");
    require(!f.label()->isHidden(), "It does not tell the name of its item");
    press(Key::Left);
    const auto last = f.dock->focusedItem();
    press(Key::Tab);
    require(last != "finder" && f.dock->focusedItem() == "finder", "It does not go round");
    press(Key::End);
    require(f.dock->focusedItem() == last, "What is before the first is not the last");
    press(Key::Left);
    require(f.dock->focusedItem() == "reference", "It stops at a separator");
    press(Key::Unknown, "b");
    press(Key::Unknown, "la");
    require(f.dock->focusedItem() == "black", "Letters do not find an item");
    f.scene.advance(1.5);
    press(Key::Unknown, "g");
    require(f.dock->focusedItem() == "green", "It adds letters to those of before");
    press(Key::Up);
    require(f.listener->asked == std::vector<std::string>{"green"}, "It does not open a menu");
    press(Key::Escape);
    f.scene.advance(0.5);
    require(!f.dock->focusedItem(), "The keyboard stays after a menu");
    window->focusSystem().focus(f.dock);
    require(f.dock->focusedItem() == "green", "It does not go on from where it was");
    press(Key::Return);
    f.scene.advance(0.5);
    require(f.listener->selected == std::vector<std::string>{"green"}, "It does not choose an item");
    require(!f.dock->focusedItem() && f.dock->glassFrame().origin.y >= 768, "It keeps the keyboard");
}

void movesWithTheKeyboard() {
    Fixture f;
    f.dock->window()->focusSystem().focus(f.dock);
    const auto press = [&](Key key, uint32_t modifiers = 0) {
        f.scene.key(key, modifiers);
        return f.dock->focusedItem().value_or("");
    };
    require(press(Key::PageDown) == "trash" && press(Key::PageDown) == "finder", "A page is not a section");
    require(press(Key::PageUp) == "trash" && press(Key::PageUp) == "finder", "A page back is not a section");
    press(Key::Right);
    press(Key::Right);
    require(press(Key::PageUp) == "finder", "A page back does not stop at the first of its section");
    const auto rest = f.order();
    press(Key::Right, Option);
    require(f.order() == rest, "One that is fixed moves");
    press(Key::Right);
    require(press(Key::Right, Option) == "red", "It does not go on with the item that moves");
    f.scene.advance(1);
    require(f.order().starts_with("finder green red blue "), "It does not move: " + f.order());
    require(f.middle("green").x < f.middle("red").x, "The icons do not change places");
    press(Key::Left, Option);
    press(Key::Left, Option);
    require(f.order() == rest, "It goes past one that is fixed");
}

void jumps() {
    Fixture f;
    const double rest = f.middle("green").y;
    f.dock->bounceItem("green");
    f.scene.advance(0.35);
    require(f.middle("green").y < rest - 10, "It does not jump");
    f.scene.advance(3);
    f.dock->stopBouncingItem("green");
    f.scene.advance(0.8);
    require(near(f.middle("green").y, rest), "It does not stop");
    f.dock->bounceItem("green", true);
    f.scene.advance(2);
    require(near(f.middle("green").y, rest) && !f.dock->hasPendingAnimations(), "It jumps more than once");

    // To call for attention, higher, lower twice, and again after a rest.
    f.dock->bounceItem("green", false, DockBounce::Attention);
    f.scene.advance(0.255);
    require(near(f.middle("green").y, rest - 69, 2), "It does not jump as high as Apple's");
    f.scene.advance(0.415);
    require(near(f.middle("green").y, rest - 34.5, 2), "The second jump is not half as high");
    f.scene.advance(0.8);
    require(near(f.middle("green").y, rest), "It does not rest");
    f.scene.advance(0.78);
    require(near(f.middle("green").y, rest - 69, 3), "It does not begin again");
}

void opensItsMenu() {
    Fixture f;
    const auto views = f.scene.window->subviews().size();
    f.scene.send(PointerPhase::Began, f.middle("red"));
    f.scene.advance(0.8);
    require(f.listener->asked == std::vector<std::string>{"red"}, "A press that stays asks for no menu");
    require(f.scene.window->subviews().size() > views, "There is no menu");
    f.scene.send(PointerPhase::Ended, f.middle("red"));
    require(f.listener->selected.empty(), "It selects too");
}

DockStack papers(DockStackStyle style) {
    DockStack stack;
    stack.style = style;
    for (int index = 1; index <= 9; ++index) {
        stack.items.push_back({.identifier = std::to_string(index), .title = "Paper"});
    }
    stack.openTitle = [](size_t left) { return std::to_string(left) + " More"; };
    return stack;
}

void opensAStack() {
    Fixture f;
    const auto stack = [&]() -> std::shared_ptr<View> {
        for (const auto &view : f.scene.window->subviews()) {
            if (view->layer()->name() == "DockStack") {
                return view;
            }
        }
        return nullptr;
    };
    f.dock->showStack("red", papers(DockStackStyle::Fan));
    require(stack() != nullptr, "There is no stack");
    f.scene.advance(0.6);
    // The first of a fan is 82 points over its icon, and seven fit under what opens the rest.
    require(stack()->subviews().size() == 8, "The fan has another number of items");
    const auto red = f.middle("red");
    f.scene.tap({red.x, red.y - 82});
    require(f.listener->chosen == std::vector<std::string>{"1"}, "A press chooses nothing of the fan");
    f.scene.advance(0.6);
    require(!stack(), "The stack stays after a choice");

    f.dock->showStack("red", papers(DockStackStyle::Automatic));
    f.scene.advance(0.6);
    require(stack()->subviews().size() == 1, "What does not fit in a fan is not in a grid");
    f.scene.tap({20, 20});
    f.scene.advance(0.6);
    require(!stack() && f.listener->chosen.size() == 1, "A press elsewhere does not close it");

    f.dock->showStack("red", papers(DockStackStyle::Grid));
    f.scene.advance(0.6);
    f.dock->showStack("red", papers(DockStackStyle::Grid));
    f.scene.advance(0.6);
    require(!stack(), "Shown again it does not close");
}

// Apple's window went from there to there. Its left and its right side were measured in a recording, 0.25
// seconds after it started.
void poursAsApples() {
    using detail::dock::Pour;
    const Pour pour{{300, 145, 420, 292}, {735.3, 700, 60, 41.7}};
    const auto isAt = [&](lightmorph::Point unit, double time, double x, double y, double tolerance) {
        const auto point = pour.at(unit, time);
        return near(point.x, x, tolerance) && near(point.y, y, tolerance);
    };
    require(isAt({0, 0}, 0, 300, 145, 0.01) && isAt({1, 1}, 0, 720, 437, 0.01), "It starts elsewhere");
    require(
        isAt({0, 0}, 0.5, 735.3, 700, 0.01) && isAt({1, 1}, 0.5, 795.3, 741.7, 0.01), "It ends elsewhere"
    );
    // By then the Dock had made half of the room.
    const Pour half{pour.window, {750, 700, 30, 41.7}};
    for (const auto &[y, left] : {std::pair{480.0, 600.0}, {544.0, 672.0}, {608.0, 724.0}}) {
        double part = 0;
        for (double unit = 0; unit <= 1; unit += 0.001) {
            if (half.at({0, unit}, 0.28).y <= y) {
                part = unit;
            }
        }
        require(near(half.at({0, part}, 0.28).x, left, 5), "Its sides close in another way than Apple's");
    }
    const Pour left{{300, 145, 420, 292}, {20, 300, 60, 41.7}, DockEdge::Left};
    require(
        near(left.at({0, 0}, 0.5).x, 20) && near(left.at({1, 1}, 0.5).y, 341.7), "It ends elsewhere at a side"
    );
}

void minimizesAView() {
    for (const auto effect : {DockMinimizeEffect::Genie, DockMinimizeEffect::Scale}) {
        Fixture f;
        const auto view = std::make_shared<View>();
        f.scene.root->view()->insertSubview(view, 0);
        view->setFrame({300, 145, 420, 292});
        f.dock->setMinimizeEffect(effect);
        int done = 0;
        f.dock->minimize(view, item("window"), [&] { ++done; });
        require(f.order().ends_with("separator window trash "), "It is not after the separator");
        require(!view->isUserInteractionEnabled(), "What is hidden takes the pointer");
        f.scene.advance(0.1);
        require(done == 0 && f.scene.root->view()->subviews().size() == 3, "It does not move");
        f.scene.advance(0.6);
        require(done == 1 && f.scene.root->view()->subviews().size() == 2, "It does not arrive");
        f.dock->restore("window", [&] { ++done; });
        require(!f.dock->frameOfItem("window"), "It is still an item");
        f.scene.advance(0.7);
        require(done == 2 && view->isUserInteractionEnabled(), "It does not come back");
        require(f.scene.root->view()->subviews().size() == 2, "Something of it stays");
    }
}
} // namespace

int main() {
    try {
        restsWhereApples();
        sidesMirror();
        growsUnderThePointer();
        saysWhatIsUnderThePointer();
        selectsWithAPress();
        waitsForRoomForAMenu();
        movesWithADrag();
        removesWithADrag();
        returnsFromAnotherSection();
        keepsARecentItem();
        resizesWithTheSeparator();
        makesRoom();
        hides();
        takesTheKeyboard();
        movesWithTheKeyboard();
        jumps();
        opensItsMenu();
        poursAsApples();
        minimizesAView();
        opensAStack();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
