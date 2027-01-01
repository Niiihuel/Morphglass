//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/NotificationList/NotificationList.h"
#include "Tests/Support/ComponentScene.h"
#include "Source/Views/NotificationList/NotificationListLayout.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;
using namespace std::chrono_literals;

struct Listener final : NotificationListDelegate {
    std::vector<std::string> selected;
    std::vector<std::string> removed;
    std::vector<std::string> hidden;

    void notificationListDidSelect(NotificationList &, const NotificationItem &item) override {
        selected.push_back(item.identifier);
    }

    void notificationListDidHide(NotificationList &, const NotificationItem &item) override {
        hidden.push_back(item.identifier);
    }

    void notificationListDidRemove(NotificationList &, const std::vector<NotificationItem> &items) override {
        for (const auto &item : items) {
            removed.push_back(item.identifier);
        }
    }
};

const auto today = NotificationItem::Date::clock::now();

NotificationItem
item(std::string name, std::string group, std::chrono::minutes ago, std::string body = "A few words.") {
    return {
        .identifier = name,
        .group = std::move(group),
        .title = name,
        .body = std::move(body),
        .date = today - ago
    };
}

// Three of an app, and one of another between them.
struct Fixture {
    ComponentScene scene{{400, 600}};
    std::shared_ptr<Listener> listener = std::make_shared<Listener>();
    std::shared_ptr<NotificationList> list = NotificationList::create(
        {item("old", "red", 9min),
         item("blue", "blue", 5min),
         item("new", "red", 1min),
         item("middle", "red", 7min)}
    );

    Fixture() {
        list->setDelegate(listener);
        list->setFrame({20, 20, 344, 500});
        scene.root->view()->addSubview(list);
        scene.advance(0.5);
    }

    std::string order() const {
        std::string result;
        for (const auto &item : list->items()) {
            result += item.identifier + " ";
        }
        return result;
    }

    double height() const {
        return list->sizeThatFits({}).height;
    }
};

void measuresAsApples() {
    const auto heightOf = [](NotificationItem item) {
        return NotificationList::create({std::move(item)})->sizeThatFits({}).height - 36;
    };
    require(near(heightOf(item("One", "", 0min)), 58), "One line");
    require(
        near(
            heightOf(item("Two", "", 0min, "Notifications may include alerts, sounds, and icon badges.")), 74
        ),
        "Two lines"
    );
    auto titled = item("Dinner", "", 0min, "Shall we meet at eight?");
    titled.subtitle = "Tonight";
    require(near(heightOf(titled), 75), "With a subtitle");
    titled.body =
        "This text has many more words than what fits in the width of a banner, so that it goes on for "
        "two, three and even four or more lines before it ends somewhere, if it ever does.";
    require(near(heightOf(titled), 107), "With a subtitle and all the lines there are");
    Fixture f;
    // A group of three of 58, a gap, one of 58, and the button.
    require(near(f.height(), 58 + 16 + 6 + 58 + 36), "The column: " + std::to_string(f.height()));
}

void tellsHowLongAgo() {
    using detail::notification::timeSince;
    require(timeSince(today - 30s, today).empty(), "Less than a minute");
    require(timeSince(today - 119s, today) == "1m ago", "A minute");
    require(timeSince(today - 3h, today) == "3h ago", "Hours");
    require(timeSince(today - 50h, today) == "2d ago", "Days");
}

void spreadsAGroup() {
    Fixture f;
    require(f.order() == "new middle old blue ", "Those of a group are not together: " + f.order());
    f.scene.tap({192, 49});
    f.scene.advance(0.6);
    require(f.list->expandedGroup() == "red", "A press does not spread it");
    require(f.listener->selected.empty(), "A press of a group selects");
    // The heading, the three, and the other group.
    const double heading = 1 + 20 + 7;
    require(near(f.height(), heading + 3 * 58 + 2 * 6 + 22 + 58 + 36), "They are not one below the other");
    f.scene.tap({192, 20 + heading + 64 + 29});
    require(f.listener->selected == std::vector<std::string>{"middle"}, "A press selects nothing");
    // The round button of the heading says what it does under the pointer, and "Show less" becomes round.
    const auto buttons = [&] {
        std::string sizes;
        for (const auto &view : f.list->subviews()) {
            for (const auto &each : view->subviews()) {
                if (std::dynamic_pointer_cast<Button>(each) && view->frame().size.height == 20) {
                    sizes += each->frame().size.width == 20 ? "round " : "long ";
                }
            }
        }
        return sizes;
    };
    require(buttons() == "long round ", "The buttons of the heading are " + buttons());
    HoverFrame frame;
    frame.location = {20 + 344 - 10, 30};
    frame.timestamp = f.scene.time;
    f.scene.scene->dispatchHover(frame);
    f.scene.advance(0.5);
    require(buttons() == "round long ", "Under the pointer they are " + buttons());
    frame.location = {192, 500};
    frame.timestamp = f.scene.time;
    f.scene.scene->dispatchHover(frame);
    f.scene.advance(0.5);
    require(buttons() == "long round ", "Once it leaves they are " + buttons());
    // "Show less" is beside the round button.
    f.scene.tap({20 + 344 - 28 - 20, 30});
    f.scene.advance(0.6);
    require(f.list->expandedGroup().empty(), "The button of the heading does not fold it");
    require(near(f.height(), 58 + 16 + 6 + 58 + 36), "The heading stays");
    f.scene.tap({192, 49});
    f.scene.advance(0.6);
    f.scene.tap({20 + 344 - 10, 30});
    f.scene.advance(0.6);
    require(f.order() == "blue ", "The round button of the heading does not remove the group: " + f.order());
}

void keepsApartThoseSeen() {
    Fixture f;
    f.list->setSeenDate(today - 6min);
    f.scene.advance(0.6);
    require(f.order() == "new blue middle old ", "Those seen are not apart: " + f.order());
    // Two alone, the heading, and a group of two.
    require(
        near(f.height(), 58 + 6 + 58 + 16 + 20 + 8 + 58 + 8 + 36),
        "With a heading: " + std::to_string(f.height())
    );
    f.scene.tap({20 + 344 - 10, 20 + 122 + 16 + 10});
    f.scene.advance(0.6);
    require(f.order() == "new blue ", "The button of the heading does not remove those seen: " + f.order());
    f.list->setSeenDate(today);
    require(near(f.height(), 58 + 6 + 58 + 36), "There is a heading with nothing over it");
}

void removes() {
    Fixture f;
    HoverFrame frame;
    frame.location = {192, 49};
    frame.timestamp = f.scene.time;
    f.scene.scene->dispatchHover(frame);
    f.scene.advance();
    // All of a group that is not spread.
    f.scene.tap({24, 26});
    f.scene.advance(0.6);
    require(f.order() == "blue ", "The button of a group does not remove it: " + f.order());
    require(f.listener->removed == std::vector<std::string>{"new", "middle", "old"}, "Nobody is told");
    // The lower button says more under the pointer, and is longer.
    const auto lower = f.list->subviews().back();
    const double width = lower->frame().size.width;
    frame.location = {192, 20 + 58 + 16 + 10};
    frame.timestamp = f.scene.time;
    f.scene.scene->dispatchHover(frame);
    f.scene.advance(0.5);
    require(lower->frame().size.width > width + 50, "The lower button does not grow under the pointer");
    f.scene.tap({192, 20 + 58 + 16 + 10});
    f.scene.advance(0.6);
    require(f.list->items().empty() && near(f.height(), 0), "The lower button does not remove all");
}

void hidesBanners() {
    ComponentScene scene{{400, 600}};
    const auto listener = std::make_shared<Listener>();
    const auto list = NotificationList::create({item("one", "", 0min)}, NotificationListStyle::Banners);
    list->setDelegate(listener);
    list->setFrame({40, 20, 344, 500});
    scene.root->view()->addSubview(list);
    scene.advance(3);
    list->setItems({item("one", "", 0min), item("two", "", 1min)});
    const auto hover = [&](lightmorph::Point point) {
        HoverFrame frame;
        frame.location = point;
        frame.timestamp = scene.time;
        scene.scene->dispatchHover(frame);
        scene.advance();
    };
    scene.advance(2.5);
    require(listener->hidden == std::vector<std::string>{"one"}, "The first one does not go away by itself");
    require(listener->removed.empty(), "One that goes away by itself is removed");
    // They wait while the pointer is over them.
    hover({200, 49});
    scene.advance(8);
    require(list->items().size() == 1, "It goes away under the pointer");
    // Once it leaves, soon.
    hover({20, 400});
    scene.advance(0.3);
    require(list->items().size() == 1, "It goes away at once");
    scene.advance(0.5);
    require(list->items().empty() && listener->hidden.back() == "two", "It stays once the pointer leaves");
    // A short drag brings it back, and one over its half puts it aside.
    list->setItems({item("three", "", 0min)});
    scene.advance(0.5);
    scene.drag({100, 49}, {250, 49});
    scene.advance(0.5);
    require(list->items().size() == 1, "A short drag puts it aside");
    scene.drag({100, 49}, {290, 49});
    scene.advance(0.5);
    require(listener->hidden.back() == "three" && list->items().empty(), "A long drag does not put it aside");
    require(list->subviews().size() == 1, "The card stays in the view");
}
} // namespace

void takesTheKeyboard() {
    Fixture f;
    const auto press = [&](Key key) {
        f.scene.scene->dispatchKey({.key = key, .pressed = true});
        f.scene.scene->dispatchKey({.key = key, .pressed = false});
        f.scene.advance(1);
    };
    press(Key::Tab);
    press(Key::Return);
    require(f.list->expandedGroup() == "red", "Return does not spread a group");
    f.list->setExpandedGroup({});
    f.scene.advance(1);
    press(Key::Delete);
    require(f.order() == "blue " && f.listener->removed.size() == 3, "Delete does not remove the group");
    press(Key::Space);
    require(f.listener->selected == std::vector<std::string>{"blue"}, "The next one is not a key away");
}

int main() {
    try {
        measuresAsApples();
        tellsHowLongAgo();
        spreadsAGroup();
        keepsApartThoseSeen();
        removes();
        hidesBanners();
        takesTheKeyboard();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
