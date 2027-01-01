//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/View/View.h"
#include <functional>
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

// How a view goes into the Dock.
enum class DockMinimizeEffect { Genie, Scale };

// While an app opens it jumps low and without rest. To call for attention it jumps high and comes to rest,
// every two seconds.
enum class DockBounce { Launch, Attention };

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
    // It is here because it runs or ran, and not because the person keeps it. Dropped among those before the
    // separator of its section it is kept, and anywhere else it goes back.
    bool isRecent = false;

    static DockItem separator(std::string identifier);

    bool operator==(const DockItem &) const = default;
};

struct DockStackItem {
    std::string identifier;
    std::string title;
    std::shared_ptr<const Image> image;
};

// Automatic is a fan for what fits in one, and a grid for more or at a side of the screen.
enum class DockStackStyle { Automatic, Fan, Grid, List };

// What a folder of the Dock shows.
struct DockStack {
    // Over a grid.
    std::string title;
    std::vector<DockStackItem> items;
    DockStackStyle style = DockStackStyle::Automatic;
    // The name of what opens the folder itself, with how many items the stack leaves out. Without it there is
    // none.
    std::function<std::string(size_t left)> openTitle;
    // Over it in a list.
    std::shared_ptr<Menu> options;
};

class DockDelegate {
    public:
    virtual ~DockDelegate() = default;

    virtual void dockDidSelectItem(Dock &, const DockItem &) {}

    // What a press of the other button opens over an item, which may be a separator. Null opens nothing.
    virtual std::shared_ptr<Menu> dockMenuForItem(Dock &, const DockItem &) {
        return nullptr;
    }

    // The person dragged an item to another place, or out of the Dock. `items` has it already, but one that
    // runs stays in them until you take it out, when it ends.
    virtual void dockDidMoveItem(Dock &, const DockItem &) {}

    virtual void dockDidRemoveItem(Dock &, const DockItem &) {}

    // The person dragged a separator.
    virtual void dockDidChangeTileSize(Dock &) {}

    virtual void dockDidSelectStackItem(Dock &, const DockItem &, const DockStackItem &) {}

    // What opens the folder itself.
    virtual void dockDidOpenStack(Dock &, const DockItem &) {}

    // Its glass or its items are elsewhere, such as at each frame of a magnification: for a window that takes
    // the pointer only where they are, or that tells others where its icons are.
    virtual void dockDidLayout(Dock &) {}

    // A menu or a stack starts to close.
    virtual void dockDidDismiss(Dock &) {}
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
    void bounceItem(const std::string &identifier, bool once = false, DockBounce bounce = DockBounce::Launch);

    void stopBouncingItem(const std::string &identifier);

    // Opens the menu of an item, as the other button does. A window that has to grow for it answers nothing
    // to `dockMenuForItem` until it has, and then asks for it with this.
    void showMenu(const std::string &identifier);

    // Shows what an item has, until something is chosen or the person presses elsewhere. Shown again, it
    // closes.
    void showStack(const std::string &identifier, DockStack stack);

    void dismissStack();

    DockMinimizeEffect minimizeEffect() const {
        return minimizeEffect_;
    }

    void setMinimizeEffect(DockMinimizeEffect effect) {
        minimizeEffect_ = effect;
    }

    // Takes a view of its window, such as one that looks like a window, into the Dock. Its new item goes
    // after the last separator and shows the view live, with its own image over a corner.
    void minimize(const std::shared_ptr<View> &view, DockItem item, std::function<void()> completion = {});

    // Takes it back to where it was, without its item. Nothing happens to other items.
    void restore(const std::string &identifier, std::function<void()> completion = {});

    // In the Dock's coordinates, where its icon is now, such as for a window that goes into it.
    std::optional<lightmorph::Rect> frameOfItem(const std::string &identifier) const;

    // The glass, whose end toward the middle of the screen is where windows may go.
    lightmorph::Rect glassFrame() const;

    // The keyboard reaches it as one view (FocusSystem), at the item where it was. The arrows along it and
    // Tab go through its items and round its ends, and with Option the arrows move the item. Page Up and Page
    // Down go to the next section. The arrow away from the edge opens a menu, Return and Space choose,
    // letters go to the item whose title starts with them, and Escape leaves.
    bool canBecomeFocused() const override {
        return true;
    }

    std::optional<FocusEffect> focusEffect() const override {
        return std::nullopt;
    }

    void focusDidChange(bool focused) override;

    bool handleKeyEvent(const KeyEvent &event) override;

    // The item that the keyboard is on.
    std::optional<std::string> focusedItem() const;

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

    bool leaves() const;

    void resize(double size);

    void select(const std::string &identifier);

    bool showMenu(const std::shared_ptr<Tile> &tile);

    bool showMenu(const std::shared_ptr<Tile> &tile, const std::shared_ptr<Menu> &menu, bool dims);

    ScreenEdge screenEdge() const;

    void pointerMoved(std::optional<lightmorph::Point> point);

    void arrange(double duration);

    void animate();

    void updateHiding();

    void focusTile(const std::shared_ptr<Tile> &tile);

    // Those that the keyboard goes through.
    std::vector<std::shared_ptr<Tile>> focusableTiles() const;

    void focusByText(const std::string &text);

    std::ptrdiff_t pageFrom(std::ptrdiff_t at, bool isBack) const;

    // To the place beside it, if the two can change theirs.
    void moveItem(const std::shared_ptr<Tile> &tile, int step);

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
    DockMinimizeEffect minimizeEffect_ = DockMinimizeEffect::Genie;
    std::unique_ptr<State> state_;
};
} // namespace morphglass
