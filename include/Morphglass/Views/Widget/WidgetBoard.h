//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Gestures/GestureRecognizer.h"
#include "Morphglass/Views/View/View.h"
#include "Morphglass/Views/Widget/Widget.h"

namespace morphglass {
namespace detail::widget {
class Gallery;
struct GalleryPick;
} // namespace detail::widget

class Button;
class GradientView;
class Label;
class NotificationList;
class ScrollView;
class ShapeView;
class TapGestureRecognizer;
class WidgetBoard;
class WidgetView;

// A widget on a board.
struct WidgetPlacement {
    // Unique on its board.
    std::string identifier;
    std::string kind;
    WidgetFamily family = WidgetFamily::Small;
    // In the board's coordinates.
    lightmorph::Point origin;

    bool operator==(const WidgetPlacement &) const = default;
};

// One that the gallery shows before the others.
struct WidgetSuggestion {
    std::string kind;
    WidgetFamily family = WidgetFamily::Small;

    bool operator==(const WidgetSuggestion &) const = default;
};

class WidgetBoardDelegate {
    public:
    virtual ~WidgetBoardDelegate() = default;

    // The person added, moved, resized or removed one: the time to save them.
    virtual void widgetBoardDidChange(WidgetBoard &) {}

    // A press of a widget, outside of the controls of its content, which opens its app.
    virtual void widgetBoardDidSelect(WidgetBoard &, const WidgetPlacement &) {}

    // "Edit Widgets…" in the menu of one. By default it shows the gallery.
    virtual void widgetBoardWantsGallery(WidgetBoard &board);

    // The gallery is out of sight.
    virtual void widgetBoardDidDismissGallery(WidgetBoard &) {}

    // The menu of a widget is about to show, and starts to go: for a window that is behind others to come over
    // them meanwhile.
    virtual void widgetBoardWillShowMenu(WidgetBoard &) {}

    virtual void widgetBoardWillEndMenu(WidgetBoard &) {}

    // The person closed the card of the gallery: the time to remember it, for `setShowsIntroduction`.
    virtual void widgetBoardDidCloseIntroduction(WidgetBoard &) {}

    // The notification center starts to go, by itself or because of `dismissCenter`, and is out of sight.
    virtual void widgetBoardWillDismissCenter(WidgetBoard &) {}

    virtual void widgetBoardDidDismissCenter(WidgetBoard &) {}
};

// The widgets of a Mac's desktop, which fill a window or a screen. A widget that is dragged near others goes
// to a place in line with them, and elsewhere it stays where it is dropped. Only the widgets take the
// pointer.
class WidgetBoard final : public View {
    public:
    // Widgets of a kind that is not among `widgets` keep their place, but are not shown.
    static std::shared_ptr<WidgetBoard>
    create(std::vector<Widget> widgets, std::vector<WidgetPlacement> placements = {});

    ~WidgetBoard() override;

    const std::vector<Widget> &widgets() const {
        return widgets_;
    }

    // Other kinds, as when an app that offers some is installed. All are made again, and an open gallery keeps
    // those that it had.
    void setWidgets(std::vector<Widget> widgets);

    const std::vector<WidgetPlacement> &placements() const {
        return placements_;
    }

    void setPlacements(std::vector<WidgetPlacement> placements);

    void setDelegate(const std::shared_ptr<WidgetBoardDelegate> &delegate) {
        delegate_ = delegate;
    }

    // Puts one at the free place beside the others that is nearest to a point, by default the first of the
    // board, and returns its identifier, or none if there is no place for it.
    std::optional<std::string>
    addWidget(const std::string &kind, WidgetFamily family, lightmorph::Point point = {});

    void removeWidget(const std::string &identifier);

    // In place if there is room for the new size, or at the nearest place with it. Returns whether there was.
    bool resizeWidget(const std::string &identifier, WidgetFamily family);

    // Asks for the timelines of a kind again, because what they show has changed.
    void reloadWidgets(const std::string &kind);

    // The panel of a widget that has a configuration, beside it.
    void configureWidget(const std::string &identifier);

    void endConfiguration();

    void setSuggestions(std::vector<WidgetSuggestion> suggestions) {
        suggestions_ = std::move(suggestions);
    }

    // Whether the gallery has a card that tells how to begin, until the person closes it.
    bool showsIntroduction() const {
        return showsIntroduction_;
    }

    // For the next time that the gallery shows.
    void setShowsIntroduction(bool shows) {
        showsIntroduction_ = shows;
    }

    // The sheet at the bottom with every widget, which are pressed or dragged to the board. Meanwhile the
    // board is edited.
    void showGallery();

    void dismissGallery();

    bool showsGallery() const {
        return gallery_ != nullptr;
    }

    // Those of the notification center, one below the other in this order. Their origins are not used.
    const std::vector<WidgetPlacement> &centerWidgets() const {
        return centerWidgets_;
    }

    void setCenterWidgets(std::vector<WidgetPlacement> widgets);

    // The column at the right with the widgets of the notification center, over the board. Its widgets are
    // dragged to the desktop, and while it is edited those of the desktop and of the gallery go to it.
    void showCenter();

    void dismissCenter();

    bool showsCenter() const {
        return showsCenter_;
    }

    // False for a board that has only the notification center: a widget that is dropped out of it goes back.
    void setHasDesktop(bool hasDesktop) {
        hasDesktop_ = hasDesktop;
    }

    // Those of the notification center, over its widgets. Give them items and a delegate.
    const std::shared_ptr<NotificationList> &notifications() const {
        return notifications_;
    }

    // Whether each has a button that removes it.
    bool isEditing() const {
        return editing_;
    }

    void setEditing(bool editing);

    // Whether they step back into the desktop, as a Mac's while there is a window over it.
    bool isDimmed() const {
        return dimmed_;
    }

    void setDimmed(bool dimmed);

    // The view of a widget, or null.
    std::shared_ptr<WidgetView> viewOfWidget(const std::string &identifier) const;

    bool pointInside(lightmorph::Point point) const override;

    // For Escape, which ends what is open.
    bool canBecomeFirstResponder() const override {
        return gallery_ || panel_ || showsCenter_;
    }

    bool handleKeyEvent(const KeyEvent &event) override;

    protected:
    void layoutSubviews() override;

    void didMoveToWindow() override;

    private:
    class Item;

    explicit WidgetBoard(std::vector<Widget> widgets);

    void install();

    void updateItems();

    void drag(Item &item, lightmorph::Rect frame, GestureState state);

    void dragFromGallery(const detail::widget::GalleryPick &pick, GestureState state);

    void placeGallery();

    void slideGallery(bool shows);

    void showOutline(std::optional<lightmorph::Rect> frame);

    std::string nextIdentifier() const;

    void installCenter();

    // Where the center's widgets and its buttons are, or to the right of the board while it does not show.
    void placeCenter();

    void slideCenter();

    // It hides at once where a widget that was already there is dragged over it, until this is dropped.
    void keepGalleryAside(lightmorph::Point point, GestureState state);

    void hideCenter(bool hides);

    void tappedBeside(TapGestureRecognizer &gesture);

    void wantGallery();

    void showClearMenu();

    // What is over what.
    void arrange();

    bool isInCenter(const std::string &identifier) const;

    // Of the center's widgets without the one that is dragged, and with the place that it would take.
    std::vector<WidgetFamily> centerFamilies(bool withHole) const;

    lightmorph::Point centerCorner() const;

    // What the notifications take over the widgets.
    double notificationsHeight() const;

    // Where an item is, also while it is in the center's column.
    lightmorph::Rect frameOnBoard(const Item &item) const;

    // Without one of them.
    std::vector<lightmorph::Rect> frames(const std::string &without = {}) const;

    lightmorph::Rect area() const;

    WidgetPlacement *placementOf(const std::string &identifier);

    void changed();

    std::vector<Widget> widgets_;
    std::vector<WidgetPlacement> placements_;
    std::weak_ptr<WidgetBoardDelegate> delegate_;
    std::vector<std::shared_ptr<Item>> items_;
    std::shared_ptr<ShapeView> outline_;
    std::vector<WidgetSuggestion> suggestions_;
    bool showsIntroduction_ = true;
    std::shared_ptr<detail::widget::Gallery> gallery_;
    bool galleryRises_ = false;
    // What is dragged from the gallery.
    std::string adding_;
    std::shared_ptr<View> panel_;
    std::string configured_;
    std::vector<WidgetPlacement> centerWidgets_;
    bool showsCenter_ = false;
    bool hasDesktop_ = true;
    // What darkens and blurs the desktop behind the center.
    std::shared_ptr<View> shade_;
    std::shared_ptr<View> haze_;
    // What the haze takes from behind a window that knows it.
    std::optional<std::string> hazeGroup_;
    std::shared_ptr<View> hazeMask_;
    std::shared_ptr<View> hazeShape_;
    // What the column shows through. What does not fit goes away towards its lower end.
    std::shared_ptr<View> center_;
    std::shared_ptr<GradientView> fade_;
    std::shared_ptr<NotificationList> notifications_;
    // When the center was last put away.
    std::optional<std::chrono::system_clock::time_point> closed_;
    // The column, whose content is the notifications, the center's widgets and its two buttons.
    std::shared_ptr<ScrollView> column_;
    std::shared_ptr<View> hint_;
    std::shared_ptr<Label> hintText_;
    std::shared_ptr<Button> edit_;
    // What it says when there is nothing in it.
    std::shared_ptr<Label> empty_;
    std::shared_ptr<Button> clear_;
    std::shared_ptr<Button> done_;
    // Of what is dragged, in the place that opens for it in the center.
    std::shared_ptr<WidgetView> copy_;
    // What is dragged, and the place that opens for it in the center.
    std::string dragged_;
    std::optional<size_t> hole_;
    bool editing_ = false;
    bool dimmed_ = false;
};
} // namespace morphglass
