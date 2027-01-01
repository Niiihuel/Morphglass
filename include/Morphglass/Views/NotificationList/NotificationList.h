//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
class Button;
class HoverGestureRecognizer;
class Image;
class Menu;
class NotificationList;
class Timer;
class WidgetBoard;

struct NotificationItem {
    using Date = std::chrono::system_clock::time_point;

    // Unique in its list.
    std::string identifier;
    // Those with the same one, such as all of an app or of a conversation, are one over the other. Without
    // it, it goes alone.
    std::string group;
    // Over those of its group once they are spread, such as the name of the app.
    std::string groupTitle;
    // Square, with the margin that Apple's icons have around their shape.
    std::shared_ptr<const Image> icon;
    std::string title;
    std::string subtitle;
    std::string body;
    // A small one at its end.
    std::shared_ptr<const Image> image;
    Date date = std::chrono::system_clock::now();
    // What can be done with it, from a button that it has while the pointer is over it.
    std::shared_ptr<Menu> actions;

    bool operator==(const NotificationItem &) const = default;
};

class NotificationListDelegate {
    public:
    virtual ~NotificationListDelegate() = default;

    // A press of one, which opens what it tells of. It stays until you take it out.
    virtual void notificationListDidSelect(NotificationList &, const NotificationItem &) {}

    // The person removed some: one, all of a group, or all. `items` has them no more.
    virtual void notificationListDidRemove(NotificationList &, const std::vector<NotificationItem> &) {}

    // Of banners: one went away by itself, or the person put it aside. Keep it in the notification center.
    virtual void notificationListDidHide(NotificationList &, const NotificationItem &) {}
};

enum class NotificationListStyle {
    // All of them, as in the notification center, with a button below that removes them.
    Center,
    // The new ones, as at the top right of the screen: each goes away by itself, or is dragged to the right.
    Banners
};

// The notifications of a Mac, in a column of 344 points. The last one of each group is over the others, and a
// press spreads them.
class NotificationList final : public View {
    public:
    static constexpr double width = 344;

    static std::shared_ptr<NotificationList> create(
        std::vector<NotificationItem> items = {}, NotificationListStyle style = NotificationListStyle::Center
    );

    ~NotificationList() override;

    // The last ones first.
    const std::vector<NotificationItem> &items() const {
        return items_;
    }

    void setItems(std::vector<NotificationItem> items, bool animated = true);

    void removeItems(const std::vector<std::string> &identifiers);

    void setDelegate(const std::shared_ptr<NotificationListDelegate> &delegate) {
        delegate_ = delegate;
    }

    // The group whose notifications are one below the other, or none.
    const std::string &expandedGroup() const {
        return expanded_;
    }

    void setExpandedGroup(std::string group);

    // Those that came until then go below the newer ones, under a heading of their own. `WidgetBoard` sets it
    // to when its center was last put away.
    void setSeenDate(std::optional<NotificationItem::Date> date);

    // The button that removes all, for a notification center that has more than notifications.
    void setShowsClearButton(bool shows);

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    protected:
    void layoutSubviews() override;

    void didMoveToWindow() override;

    private:
    friend class WidgetBoard;
    class Card;
    class Heading;

    void install();

    // Those of `folded`, which were spread, go under the first of them.
    void arrange(std::vector<NotificationItem> items, bool animated, const std::string &folded);

    // What a person does with the button of a card, of a heading, or with that below all.
    void dismiss(const std::function<bool(const NotificationItem &)> &goes);

    void pressed(const Card &card);

    void hide(Card &card);

    // The button below all says more under the pointer.
    void hoveredClear(HoverGestureRecognizer &gesture);

    void placeClear();

    // Starts the time of the banners that have none yet, or of all when the pointer leaves them.
    void startTimers(bool again);

    void stopTimers();

    void updateTimes();

    std::vector<double> heights() const;

    std::vector<NotificationItem> items_;
    std::vector<std::shared_ptr<Card>> cards_;
    std::vector<std::shared_ptr<Heading>> headings_;
    std::optional<NotificationItem::Date> seen_;
    // For how long ago each came.
    std::shared_ptr<Timer> clock_;
    std::shared_ptr<Button> clear_;
    std::string expanded_;
    NotificationListStyle style_ = NotificationListStyle::Center;
    bool showsClear_ = true;
    bool isHovered_ = false;
    bool isClearGrown_ = false;
    double clearTop_ = 0;
    // Runs with the animation of the cards.
    std::function<void()> heightDidChange_;
    std::weak_ptr<NotificationListDelegate> delegate_;
};
} // namespace morphglass
