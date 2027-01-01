//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include "Morphglass/Views/Widget/Widget.h"

namespace morphglass {
class PanGestureRecognizer;
class ShapeView;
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

class WidgetBoardDelegate {
    public:
    virtual ~WidgetBoardDelegate() = default;

    // The person added, moved, resized or removed one: the time to save them.
    virtual void widgetBoardDidChange(WidgetBoard &) {}

    // A press of a widget, outside of the controls of its content, which opens its app.
    virtual void widgetBoardDidSelect(WidgetBoard &, const WidgetPlacement &) {}

    // "Edit Widgets…" in the menu of one. By default it only turns editing on.
    virtual void widgetBoardWantsGallery(WidgetBoard &board);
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

    private:
    class Item;

    explicit WidgetBoard(std::vector<Widget> widgets);

    void install();

    void updateItems();

    void dragged(Item &item, PanGestureRecognizer &gesture);

    void showOutline(std::optional<lightmorph::Rect> frame);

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
    bool editing_ = false;
    bool dimmed_ = false;
};
} // namespace morphglass
