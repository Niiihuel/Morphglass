//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/View/View.h"
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
class ContextMenuInteraction;
class Dock;
class HoverGestureRecognizer;
class LongPressGestureRecognizer;
class Menu;

namespace detail::dock {
struct Magnification;
struct Metrics;
struct Span;
} // namespace detail::dock

// The edge of its bounds where a Dock is.
enum class DockEdge { Bottom, Left, Right };

struct DockItem {
    // Unique in its Dock: an item keeps its place on the screen while it has the same one.
    std::string identifier;
    // Shown over it under the pointer.
    std::string title;
    // Square, with the margin that Apple's icons have around their shape.
    std::shared_ptr<const Image> image;
    // Over its corner, unless it is empty.
    std::string badge;
    // Whether it has a dot.
    bool isRunning = false;
    // It can be dragged neither to another place nor out of the Dock.
    bool isFixed = false;
    bool isSeparator = false;

    static DockItem separator(std::string identifier);

    bool operator==(const DockItem &) const = default;
};

class DockDelegate {
    public:
    virtual ~DockDelegate() = default;

    virtual void dockDidSelectItem(Dock &, const DockItem &) {}

    // What a press of the other button opens over an item, which may be a separator. Null opens nothing.
    virtual std::shared_ptr<Menu> dockMenuForItem(Dock &, const DockItem &) {
        return nullptr;
    }

    // The person dragged an item to another place, or out of the Dock. `items` has it already.
    virtual void dockDidMoveItem(Dock &, const DockItem &) {}

    virtual void dockDidRemoveItem(Dock &, const DockItem &) {}
};

// The Dock of a Mac: a row of icons on glass at an edge of its bounds, which are those of a window or a
// screen, in the middle of what the safe area leaves. Only the glass and the icons take the pointer. Icons
// grow under the pointer, are dragged to another place between two separators and out of the Dock, and jump
// while they wait for something.
class Dock final : public View {
    public:
    static std::shared_ptr<Dock> create(std::vector<DockItem> items = {});

    ~Dock() override;

    const std::vector<DockItem> &items() const {
        return items_;
    }

    // Those that come and go make or leave their room, and the others move.
    void setItems(std::vector<DockItem> items, bool animated = true);

    void setDelegate(const std::shared_ptr<DockDelegate> &delegate) {
        delegate_ = delegate;
    }

    // The side of the icons, 64 points by default. They are smaller where they do not fit.
    double tileSize() const {
        return tileSize_;
    }

    void setTileSize(double size);

    // How large an icon gets under the pointer. Without one they stay as they are.
    std::optional<double> magnifiedSize() const {
        return magnifiedSize_;
    }

    void setMagnifiedSize(std::optional<double> size);

    DockEdge edge() const {
        return edge_;
    }

    void setEdge(DockEdge edge);

    // Whether it leaves while the pointer is elsewhere, and comes back when it waits at the edge.
    bool autohides() const {
        return autohides_;
    }

    void setAutohides(bool autohides);

    // It jumps until it is told to stop, or once. The last jump always ends.
    void bounceItem(const std::string &identifier, bool once = false);

    void stopBouncingItem(const std::string &identifier);

    // In the Dock's coordinates, where its icon is now, such as for a window that goes into it.
    std::optional<lightmorph::Rect> frameOfItem(const std::string &identifier) const;

    // The glass, whose end toward the middle of the screen is where windows may go.
    lightmorph::Rect glassFrame() const;

    bool pointInside(lightmorph::Point point) const override;

    std::shared_ptr<View> hitTest(lightmorph::Point point) override;

    protected:
    void layoutSubviews() override;

    bool advanceAnimations(double timestamp) override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    void didMoveToWindow() override;

    private:
    struct State;
    class Tile;
    class MenuInteraction;
    friend class Tile;

    Dock();

    void install();

    void hovered(HoverGestureRecognizer &gesture);

    void pressed(LongPressGestureRecognizer &gesture);

    void held(LongPressGestureRecognizer &gesture);

    void beginDrag(const std::shared_ptr<Tile> &tile);

    void drag(lightmorph::Point point);

    void endDrag(bool cancelled);

    void finishRemoval();

    void select(const std::string &identifier);

    bool showMenu(const std::shared_ptr<Tile> &tile);

    void pointerMoved(std::optional<lightmorph::Point> point);

    void arrange(double duration);

    void animate();

    void updateHiding();

    void updateLabel();

    void place();

    void placeLabel();

    void moveTile(Tile &tile, lightmorph::Point point, double part);

    void resolveGlass();

    std::shared_ptr<Tile> tileAt(lightmorph::Point point) const;

    double length() const;

    double along(lightmorph::Point point) const;

    double across(lightmorph::Point point) const;

    lightmorph::Rect rectAt(const detail::dock::Span &along, const detail::dock::Span &across) const;

    detail::dock::Metrics metrics() const;

    double hiddenOffset() const;

    double start() const;

    std::optional<detail::dock::Magnification> magnification() const;

    detail::dock::Span spanOf(const Tile &tile) const;

    std::vector<DockItem> items_;
    std::weak_ptr<DockDelegate> delegate_;
    double tileSize_ = 64;
    std::optional<double> magnifiedSize_;
    DockEdge edge_ = DockEdge::Bottom;
    bool autohides_ = false;
    std::unique_ptr<State> state_;
};
} // namespace morphglass
