//
//  Dock.cpp
//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Morphglass/Views/Dock/Dock.h"
#include "Source/Glass/GlassGroupView/GlassGroupView.h"
#include "Source/Glass/ViewGlass/ViewGlass.h"
#include "Source/Menus/ContextMenu/Internal/ContextMenuView.h"
#include "Source/Menus/ContextMenuInteraction/Internal/VariableGestureContextMenuInteraction/VariableGestureContextMenuInteraction.h"
#include "Source/Views/Dock/DockBalloon.h"
#include "Source/Views/Dock/DockLayout.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Gestures/LongPressGestureRecognizer/LongPressGestureRecognizer.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Scene/MultiplyColorFilter.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace morphglass {
using namespace detail::dock;

namespace {
// Measured on macOS 27, for pictures of 64 points where it depends on their size.
constexpr double magnifyDuration = 0.15;
constexpr double moveDuration = 0.26;
constexpr double dropDuration = 0.33;
constexpr double roomDuration = 0.5;
constexpr double hideDuration = 0.25;
constexpr double fadeDuration = 0.25;
constexpr double hopDuration = 0.7;
constexpr double hopHeight = 18.0 / 64;
// What leaves goes this much farther than the glass.
constexpr double hiddenGap = 5;
constexpr double labelHeight = 26;
constexpr double labelInset = 13;
constexpr double labelSize = 13;
// From the picture to the end of the label's arrow.
constexpr double labelGap = 12;
// From the glass to the end of a menu's arrow.
constexpr double menuGap = 3;
constexpr double dotSide = 4;
constexpr double dotGap = 6;
constexpr double badgeHeight = 25.0 / 64;
constexpr double badgeTextSize = 12.0 / 64;
constexpr double badgeInset = 4.0 / 64;
constexpr lightmorph::Color badgeColor{1, 0.231F, 0.188F, 0.94F};
constexpr double separatorInset = 11;
constexpr float pressedShade = 0.478F;
constexpr double menuHold = 0.5;
// What the pointer moves before it drags an item.
constexpr double dragSlop = 4;
// How far from the glass an item that is dropped leaves the Dock.
constexpr double removalDistance = 48;
// What the pointer touches at the edge of the screen for a Dock that is hidden.
constexpr double revealStrip = 2;

// A number on its way to another, that eases in and out.
struct Ramp {
    double from = 0;
    double to = 0;
    double duration = 0;
    double start = -1;

    bool isRunning() const {
        return duration > 0;
    }

    double at(double time) const {
        if (!isRunning() || start < 0) {
            return isRunning() ? from : to;
        }
        const double t = std::clamp((time - start) / duration, 0.0, 1.0);
        return std::lerp(from, to, t * t * (3 - 2 * t));
    }

    void set(double value) {
        *this = {value, value};
    }

    void go(double value, double time, double seconds) {
        if (value == to) {
            return;
        }
        *this = {at(time), value, seconds, -1};
    }

    // Starts with the first frame that it is in, and tells whether it goes on.
    bool advance(double time) {
        if (isRunning() && start < 0) {
            start = time;
        } else if (isRunning() && time - start >= duration) {
            set(to);
        }
        return isRunning();
    }
};

bool isGone(const GestureState state) {
    return state == GestureState::Ended || state == GestureState::Cancelled || state == GestureState::Failed;
}
} // namespace

DockItem DockItem::separator(std::string identifier) {
    DockItem item;
    item.identifier = std::move(identifier);
    item.isSeparator = true;
    item.isFixed = true;
    return item;
}

class Dock::Tile final : public Control {
    public:
    Tile(Dock &dock, DockItem item) : dock_(dock), item_(std::move(item)) {
        layer()->setName("DockItem");
        for (const auto &part : std::initializer_list<std::shared_ptr<View>>{picture_, badge_, dot_, line_}) {
            part->setUserInteractionEnabled(false);
        }
        picture_->setContentGravity(lightmorph::ContentGravity::Resize);
        picture_->layer()->setShadowColor(lightmorph::Color{0, 0, 0, 1});
        picture_->layer()->setShadowOpacity(0.2F);
        picture_->layer()->setShadowRadius(2);
        picture_->layer()->setShadowOffset({0, 1});
        badge_->setBackgroundColor(Color(badgeColor));
        badge_->layer()->setShadowColor(lightmorph::Color{0, 0, 0, 1});
        badge_->layer()->setShadowOpacity(0.3F);
        badge_->layer()->setShadowRadius(2);
        badge_->layer()->setShadowOffset({0, 1});
        badgeText_->setTextColor(Color::white());
        dot_->setBackgroundColor(Color::label());
        dot_->layer()->setCornerRadius(dotSide / 2);
    }

    void install() {
        for (const auto &part : std::initializer_list<std::shared_ptr<View>>{line_, dot_, picture_, badge_}) {
            addSubview(part);
        }
        badge_->addSubview(badgeText_);
        update();
    }

    const DockItem &item() const {
        return item_;
    }

    void setItem(const DockItem &item) {
        if (item_ != item) {
            item_ = item;
            update();
        }
    }

    void setDimmed(bool dimmed) {
        if (dimmed_ != dimmed) {
            dimmed_ = dimmed;
            std::vector<std::shared_ptr<lightmorph::Filter>> filters;
            if (dimmed) {
                const auto shade = std::make_shared<lightmorph::MultiplyColorFilter>();
                shade->setColor({pressedShade, pressedShade, pressedShade, 1});
                filters.push_back(shade);
            }
            picture_->layer()->setFilters(std::move(filters));
        }
    }

    // `across` is where the middle of the picture is, from the edge of the screen, and `hop` how far it is
    // from there.
    void place(const Span &span, double side, double across, double hop, double thickness) {
        const auto edge = dock_.edge_;
        setFrame(dock_.rectAt(span, {0, thickness + edgeGap}));
        const double middle = span.length / 2;
        const auto at = [&](double along, double from) -> lightmorph::Point {
            const auto size = bounds().size;
            return edge == DockEdge::Bottom ? lightmorph::Point{along, size.height - from}
                   : edge == DockEdge::Left ? lightmorph::Point{from, along}
                                            : lightmorph::Point{size.width - from, along};
        };
        const auto center = at(middle, across + hop);
        picture_->setFrame({center.x - side / 2, center.y - side / 2, side, side});
        const auto dot = at(middle, edgeGap + dotGap);
        dot_->setFrame({dot.x - dotSide / 2, dot.y - dotSide / 2, dotSide, dotSide});
        if (item_.isSeparator) {
            const auto end = at(middle, edgeGap + thickness / 2);
            const double length = std::max(0.0, thickness - 2 * separatorInset);
            line_->setFrame(
                edge == DockEdge::Bottom
                    ? lightmorph::Rect{std::round(end.x - 0.5), end.y - length / 2, 1, length}
                    : lightmorph::Rect{end.x - length / 2, std::round(end.y - 0.5), length, 1}
            );
        }
        if (!item_.badge.empty() && side > 0) {
            const double height = side * badgeHeight;
            badgeText_->setFont(Font::systemFont(side * badgeTextSize, FontWeight::Medium));
            const auto text = badgeText_->sizeThatFits({1000, 1000});
            const double width = std::max(height, text.width + 2 * side * badgeInset);
            badge_->setFrame({center.x + side / 2 - width, center.y - side / 2, width, height});
            badge_->layer()->setCornerRadius(height / 2);
            // On whole points in the window.
            const auto rest = [](double value) { return value - std::floor(value); };
            const double left = rest(frame().origin.x + badge_->frame().origin.x);
            const double top = rest(frame().origin.y + badge_->frame().origin.y);
            badgeText_->setFrame(
                {std::round((width - text.width) / 2 + left) - left,
                 std::round((height - text.height) / 2 + top) - top,
                 text.width,
                 text.height}
            );
        }
    }

    // In the Dock.
    lightmorph::Rect pictureFrame() const {
        auto rect = picture_->frame();
        rect.origin.x += frame().origin.x;
        rect.origin.y += frame().origin.y;
        return rect;
    }

    // Where it starts in the Dock at rest, in places, and how many it takes.
    Ramp slot;
    Ramp taken;
    Ramp dot;
    bool isLeaving = false;
    // While it jumps, since when. It waits for the first frame below 0.
    std::optional<double> hopStart;
    bool hopsOnce = false;

    void fadeDot(double alpha) {
        dot_->setAlpha(alpha);
    }

    protected:
    std::string defaultAccessibilityLabel() const override {
        return item_.title;
    }

    std::string defaultAccessibilityValue() const override {
        return item_.badge;
    }

    bool isAccessibilityElementByDefault() const override {
        return !item_.isSeparator;
    }

    void sendActionsForEvents(ControlEvent events, const Event *) override {
        // From the keyboard or an assistive technology: the Dock takes the pointer itself.
        if (events == ControlEvent::TouchUpInside) {
            dock_.select(item_.identifier);
        }
    }

    private:
    void update() {
        picture_->setImage(item_.image);
        badgeText_->setText(item_.badge);
        badge_->setHidden(item_.badge.empty());
        line_->setHidden(!item_.isSeparator);
        line_->setBackgroundColor(Color::label().withAlphaComponent(separatorAlpha));
        picture_->setHidden(item_.isSeparator);
        setEnabled(!item_.isSeparator);
        dock_.setNeedsLayout();
    }

    static constexpr float separatorAlpha = 0.43F;
    // It is in the Dock.
    Dock &dock_;
    DockItem item_;
    bool dimmed_ = false;
    std::shared_ptr<ImageView> picture_ = std::make_shared<ImageView>();
    std::shared_ptr<View> badge_ = std::make_shared<View>();
    std::shared_ptr<Label> badgeText_ = std::make_shared<Label>();
    std::shared_ptr<View> dot_ = std::make_shared<View>();
    std::shared_ptr<View> line_ = std::make_shared<View>();
};

struct Dock::State {
    std::shared_ptr<detail::glass::GlassGroupView> glass;
    lightmorph::Size glassSize;
    std::vector<std::shared_ptr<Tile>> tiles;
    std::shared_ptr<Balloon> label;
    std::shared_ptr<Label> labelText;
    // The item it is over, which keeps its place while it fades.
    std::weak_ptr<Tile> labeled;
    Ramp labelAlpha;
    Ramp total;
    Ramp magnified;
    Ramp hidden;
    std::optional<lightmorph::Point> pointer;
    // The last one that was over the Dock, where it goes on being large while it goes back.
    double magnet = 0;
    double time = 0;

    std::weak_ptr<Tile> pressed;
    lightmorph::Point pressPoint;
    std::shared_ptr<Tile> dragged;
    // Of the middle of the picture to the pointer.
    lightmorph::Point grab;
    lightmorph::Point dragPoint;
    bool isOut = false;
    // Where a dropped picture comes from, and how far it is.
    lightmorph::Point dropPoint;
    std::shared_ptr<Tile> dropped;
    Ramp drop;
    // Leaves the Dock where it was dropped.
    std::shared_ptr<Tile> removed;
    Ramp removedAlpha;

    std::shared_ptr<HoverGestureRecognizer> hover = std::make_shared<HoverGestureRecognizer>();
    std::shared_ptr<LongPressGestureRecognizer> press = std::make_shared<LongPressGestureRecognizer>(0);
    std::shared_ptr<LongPressGestureRecognizer> hold = std::make_shared<LongPressGestureRecognizer>(menuHold);
    std::shared_ptr<MenuInteraction> menus;

    std::shared_ptr<Tile> tileOf(const std::string &identifier) const {
        const auto found = std::ranges::find_if(tiles, [&](const auto &tile) {
            return tile->item().identifier == identifier && !tile->isLeaving;
        });
        return found == tiles.end() ? nullptr : *found;
    }
};

// Opens the menu of the item under the pointer, for the other button and for a press that stays.
class Dock::MenuInteraction final : public ContextMenuInteractionDelegate {
    public:
    explicit MenuInteraction(Dock &dock) : dock_(dock) {}

    std::shared_ptr<ContextMenuConfiguration>
    configurationForMenuAtLocation(ContextMenuInteraction &, lightmorph::Point location) override {
        tile_ = dock_.tileAt(location);
        return tile_.lock() ? ContextMenuConfiguration::create({}, {}) : nullptr;
    }

    bool present() {
        return dock_.showMenu(tile_.lock());
    }

    void setTile(const std::shared_ptr<Tile> &tile) {
        tile_ = tile;
    }

    std::weak_ptr<detail::contextMenu::ContextMenuView> active;
    std::shared_ptr<detail::contextMenu::VariableGestureContextMenuInteraction> secondary;

    private:
    Dock &dock_;
    std::weak_ptr<Tile> tile_;
};

Dock::Dock() : state_(std::make_unique<State>()) {
    layer()->setName("Dock");
}

Dock::~Dock() = default;

std::shared_ptr<Dock> Dock::create(std::vector<DockItem> items) {
    std::shared_ptr<Dock> dock(new Dock());
    dock->install();
    dock->setItems(std::move(items), false);
    return dock;
}

void Dock::install() {
    const auto self = std::static_pointer_cast<Dock>(shared_from_this());
    state_->glass = std::make_shared<detail::glass::GlassGroupView>();
    state_->glass->setUserInteractionEnabled(false);
    addSubview(state_->glass);
    state_->labelText = std::make_shared<Label>();
    state_->labelText->setFont(Font::systemFont(labelSize));
    state_->labelText->setTextAlignment(TextAlignment::Center);
    state_->label = std::make_shared<Balloon>(labelArrow, labelHeight / 2);
    state_->label->layer()->setName("DockLabel");
    state_->label->install(state_->labelText);
    state_->label->setUserInteractionEnabled(false);
    state_->label->setHidden(true);
    addSubview(state_->label);

    state_->hover->addTarget(self, &Dock::hovered);
    addGestureRecognizer(state_->hover);
    for (const auto &gesture : {state_->press, state_->hold}) {
        gesture->setSimultaneousRecognition([](const auto &) { return true; });
        addGestureRecognizer(gesture);
    }
    state_->press->addTarget(self, &Dock::pressed);
    state_->hold->addTarget(self, &Dock::held);
    state_->menus = std::make_shared<MenuInteraction>(*this);
    state_->menus->secondary = std::make_shared<detail::contextMenu::VariableGestureContextMenuInteraction>(
        state_->menus, [menus = std::weak_ptr(state_->menus)] {
            const auto owner = menus.lock();
            return owner && owner->present();
        }
    );
    addInteraction(state_->menus->secondary);
}

// Geometry. Along the Dock a length starts at the left or at the top, and across it at the edge of the
// screen.
double Dock::length() const {
    const auto insets = safeAreaInsets();
    return edge_ == DockEdge::Bottom ? bounds().size.width - insets.left - insets.right
                                     : bounds().size.height - insets.top - insets.bottom;
}

double Dock::along(lightmorph::Point point) const {
    return edge_ == DockEdge::Bottom ? point.x : point.y;
}

double Dock::across(lightmorph::Point point) const {
    const auto size = bounds().size;
    return (edge_ == DockEdge::Bottom ? size.height - point.y
            : edge_ == DockEdge::Left ? point.x
                                      : size.width - point.x) +
           hiddenOffset();
}

lightmorph::Rect Dock::rectAt(const Span &along, const Span &across) const {
    const auto size = bounds().size;
    const double start = across.start - hiddenOffset();
    switch (edge_) {
        case DockEdge::Left:
            return {start, along.start, across.length, along.length};
        case DockEdge::Right:
            return {size.width - start - across.length, along.start, across.length, along.length};
        default:
            return {along.start, size.height - start - across.length, along.length, across.length};
    }
}

Metrics Dock::metrics() const {
    return metricsFor(fittingSize(tileSize_, state_->total.at(state_->time), length()));
}

double Dock::hiddenOffset() const {
    return state_->hidden.at(state_->time) * (metrics().thickness() + edgeGap + hiddenGap);
}

double Dock::start() const {
    const auto insets = safeAreaInsets();
    return (edge_ == DockEdge::Bottom ? insets.left : insets.top) +
           (length() - state_->total.at(state_->time) * metrics().place()) / 2;
}

std::optional<Magnification> Dock::magnification() const {
    const double amount = state_->magnified.at(state_->time);
    return magnifiedSize_ && amount > 0
               ? std::optional(Magnification{state_->magnet, *magnifiedSize_, amount})
               : std::nullopt;
}

Span Dock::spanOf(const Tile &tile) const {
    const auto metrics = this->metrics();
    return detail::dock::magnified(
        {start() + tile.slot.at(state_->time) * metrics.place(),
         tile.taken.at(state_->time) * metrics.place()},
        metrics,
        magnification()
    );
}

lightmorph::Rect Dock::glassFrame() const {
    const auto metrics = this->metrics();
    const auto span = detail::dock::magnified(
        Span{start(), state_->total.at(state_->time) * metrics.place()}, metrics, magnification()
    );
    // There is none before it is on a screen.
    const double scale = std::max(1.0, traitCollection().displayScale);
    const double first = std::round((span.start - metrics.padding) * scale) / scale;
    const double last = std::round((span.end() + metrics.padding) * scale) / scale;
    return rectAt({first, last - first}, {edgeGap, metrics.thickness()});
}

std::optional<lightmorph::Rect> Dock::frameOfItem(const std::string &identifier) const {
    const auto tile = state_->tileOf(identifier);
    return tile ? std::optional(tile->pictureFrame()) : std::nullopt;
}

std::shared_ptr<Dock::Tile> Dock::tileAt(lightmorph::Point point) const {
    const double position = along(point);
    const double from = across(point);
    const auto metrics = this->metrics();
    for (const auto &tile : state_->tiles) {
        const auto span = spanOf(*tile);
        const double tall =
            std::max(metrics.thickness(), tile->item().isSeparator ? 0 : span.length + metrics.across);
        if (!tile->isLeaving && position >= span.start && position < span.end() && from >= 0 &&
            from < tall + edgeGap) {
            return tile;
        }
    }
    return nullptr;
}

bool Dock::pointInside(lightmorph::Point point) const {
    if (autohides_ && state_->hidden.to > 0) {
        return across(point) - hiddenOffset() < revealStrip;
    }
    // A point under the glass, at the very edge of the screen, is in it too.
    const auto glass = glassFrame();
    const double from = across(point);
    const double position = along(point);
    const double first = along(glass.origin);
    const double last = first + (edge_ == DockEdge::Bottom ? glass.size.width : glass.size.height);
    return (from >= 0 && from < metrics().thickness() + edgeGap && position >= first && position < last) ||
           tileAt(point);
}

std::shared_ptr<View> Dock::hitTest(lightmorph::Point point) {
    return !isHidden() && isUserInteractionEnabled() && pointInside(point) ? shared_from_this() : nullptr;
}

// Items.
void Dock::setItems(std::vector<DockItem> items, bool animated) {
    items_ = std::move(items);
    const bool moves = animated && window();
    std::vector<std::shared_ptr<Tile>> tiles;
    for (const auto &item : items_) {
        auto tile = state_->tileOf(item.identifier);
        if (tile) {
            if (tile->item().isRunning != item.isRunning) {
                tile->dot.go(item.isRunning ? 1 : 0, state_->time, moves ? fadeDuration : 0);
            }
            tile->setItem(item);
        } else {
            tile = std::make_shared<Tile>(*this, item);
            tile->install();
            tile->dot.set(item.isRunning ? 1 : 0);
            // Above the glass and under the label.
            insertSubview(tile, subviews().size() - 1);
        }
        tiles.push_back(tile);
    }
    // One that leaves closes its room where it is, after the one that was before it.
    for (size_t index = 0; index < state_->tiles.size(); ++index) {
        const auto &tile = state_->tiles[index];
        if (std::ranges::find(tiles, tile) != tiles.end()) {
            continue;
        }
        if (!moves || tile == state_->removed) {
            tile->removeFromSuperview();
            continue;
        }
        tile->isLeaving = true;
        const auto before = index == 0 ? tiles.begin() : std::ranges::find(tiles, state_->tiles[index - 1]);
        tiles.insert(before == tiles.end() || index == 0 ? before : std::next(before), tile);
    }
    state_->tiles = std::move(tiles);
    arrange(moves ? roomDuration : 0);
}

void Dock::arrange(double duration) {
    double slot = 0;
    for (const auto &tile : state_->tiles) {
        const bool isGone = tile->isLeaving || (tile == state_->dragged && state_->isOut);
        const double taken = isGone ? 0 : tile->item().isSeparator ? separatorPlaces : 1;
        // A new one comes where it will be.
        if (tile->slot.to == 0 && tile->taken.to == 0) {
            tile->slot.set(slot);
        }
        tile->slot.go(slot, state_->time, duration);
        tile->taken.go(taken, state_->time, duration);
        slot += taken;
    }
    state_->total.go(slot, state_->time, duration);
    animate();
}

void Dock::animate() {
    setNeedsLayout();
    setNeedsAnimationUpdate();
}

void Dock::setTileSize(double size) {
    tileSize_ = std::clamp(size, 16.0, 128.0);
    animate();
}

void Dock::setMagnifiedSize(std::optional<double> size) {
    magnifiedSize_ = size;
    animate();
}

void Dock::setEdge(DockEdge edge) {
    edge_ = edge;
    animate();
}

void Dock::setAutohides(bool autohides) {
    autohides_ = autohides;
    updateHiding();
}

void Dock::updateHiding() {
    const bool stays = !autohides_ || state_->pointer || state_->dragged || state_->menus->active.lock();
    state_->hidden.go(stays ? 0 : 1, state_->time, window() ? hideDuration : 0);
    animate();
}

void Dock::bounceItem(const std::string &identifier, bool once) {
    if (const auto tile = state_->tileOf(identifier)) {
        if (!tile->hopStart) {
            tile->hopStart = -1;
        }
        tile->hopsOnce = once;
        animate();
    }
}

void Dock::stopBouncingItem(const std::string &identifier) {
    if (const auto tile = state_->tileOf(identifier)) {
        tile->hopsOnce = true;
    }
}

// The pointer.
void Dock::hovered(HoverGestureRecognizer &gesture) {
    const auto location = isGone(gesture.state()) ? std::nullopt : gesture.locationInView(shared_from_this());
    pointerMoved(location);
}

void Dock::pointerMoved(std::optional<lightmorph::Point> point) {
    // A menu keeps the Dock as it was.
    if (state_->menus->active.lock()) {
        return;
    }
    state_->pointer = point;
    if (point) {
        state_->magnet = along(*point);
    }
    state_->magnified.go(point && magnifiedSize_ ? 1 : 0, state_->time, magnifyDuration);
    updateHiding();
    updateLabel();
}

void Dock::updateLabel() {
    const bool isBusy = state_->menus->active.lock() || state_->dragged || state_->hidden.to > 0;
    const auto tile = !isBusy && state_->pointer ? tileAt(*state_->pointer) : nullptr;
    const bool shows = tile && !tile->item().title.empty();
    if (shows) {
        state_->labeled = tile;
        state_->labelText->setText(tile->item().title);
    }
    state_->labelAlpha.go(shows ? 1 : 0, state_->time, fadeDuration);
    animate();
}

void Dock::select(const std::string &identifier) {
    const auto tile = state_->tileOf(identifier);
    const auto delegate = delegate_.lock();
    if (tile && delegate && !tile->item().isSeparator) {
        const auto item = tile->item();
        delegate->dockDidSelectItem(*this, item);
    }
}

void Dock::pressed(LongPressGestureRecognizer &gesture) {
    const auto point = gesture.locationInView(shared_from_this());
    if (gesture.state() == GestureState::Began && point) {
        const auto tile = tileAt(*point);
        if (tile && !tile->item().isSeparator) {
            state_->pressed = tile;
            state_->pressPoint = *point;
            tile->setDimmed(true);
        }
        return;
    }
    const auto tile = state_->pressed.lock();
    if (state_->dragged) {
        if (isGone(gesture.state())) {
            endDrag(gesture.state() != GestureState::Ended);
        } else if (point) {
            drag(*point);
        }
        return;
    }
    if (!tile) {
        return;
    }
    if (gesture.state() == GestureState::Changed && point) {
        const double moved = std::hypot(point->x - state_->pressPoint.x, point->y - state_->pressPoint.y);
        if (moved > dragSlop && !tile->item().isFixed) {
            beginDrag(tile);
            drag(*point);
        } else {
            tile->setDimmed(tileAt(*point) == tile);
        }
    } else if (isGone(gesture.state())) {
        state_->pressed.reset();
        tile->setDimmed(false);
        if (gesture.state() == GestureState::Ended && point && tileAt(*point) == tile) {
            select(tile->item().identifier);
        }
    }
}

void Dock::held(LongPressGestureRecognizer &gesture) {
    if (const auto tile = state_->pressed.lock();
        tile && !state_->dragged && gesture.state() == GestureState::Began) {
        state_->menus->setTile(tile);
        if (state_->menus->present()) {
            state_->pressed.reset();
        }
    }
}

bool Dock::showMenu(const std::shared_ptr<Tile> &tile) {
    const auto delegate = delegate_.lock();
    const auto host = window();
    const auto menu = tile && delegate && host ? delegate->dockMenuForItem(*this, tile->item()) : nullptr;
    if (!menu || menu->children().empty()) {
        return false;
    }
    const auto span = spanOf(*tile);
    const double top = std::max(metrics().thickness(), span.length + metrics().across) + edgeGap + menuGap;
    const auto end = rectAt({span.middle(), 0}, {top, 0}).origin;
    const auto tip = convertPointToView(end, host);
    if (!tip) {
        return false;
    }
    detail::contextMenu::ContextMenuSource source;
    source.attachmentPoint = *tip;
    source.arrowEdge = edge_ == DockEdge::Bottom ? ScreenEdge::Bottom
                       : edge_ == DockEdge::Left ? ScreenEdge::Left
                                                 : ScreenEdge::Right;
    source.groupRect = source.itemRect = {tip->x, tip->y, 0, 0};
    source.sender = shared_from_this();
    source.rightToLeft = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const auto view = std::make_shared<detail::contextMenu::ContextMenuView>(menu, std::move(source));
    view->setWillDismiss([weak = weak_from_this(), item = std::weak_ptr(tile)] {
        if (const auto self = std::static_pointer_cast<Dock>(weak.lock())) {
            self->state_->menus->active.reset();
            if (const auto tile = item.lock()) {
                tile->setDimmed(false);
            }
            // The pointer may be anywhere by now: the next time it moves tells.
            self->pointerMoved(std::nullopt);
        }
    });
    tile->setDimmed(true);
    state_->menus->active = view;
    updateLabel();
    host->addSubview(view);
    view->setFrame(host->bounds());
    view->present(true);
    return true;
}

// Dragging.
void Dock::beginDrag(const std::shared_ptr<Tile> &tile) {
    const auto frame = tile->pictureFrame();
    state_->dragged = tile;
    state_->pressed.reset();
    state_->isOut = false;
    state_->grab = {
        frame.origin.x + frame.size.width / 2 - state_->pressPoint.x,
        frame.origin.y + frame.size.height / 2 - state_->pressPoint.y
    };
    tile->setDimmed(false);
    // Over the others, and under the label.
    insertSubview(tile, subviews().size() - 2);
    updateLabel();
}

void Dock::drag(lightmorph::Point point) {
    state_->dragPoint = point;
    const bool isOut = across(point) > metrics().thickness() + edgeGap;
    const auto &tiles = state_->tiles;
    const auto found = std::ranges::find(tiles, state_->dragged);
    if (found == tiles.end()) {
        return;
    }
    const size_t from = found - tiles.begin();
    size_t to = from;
    if (!isOut) {
        const double position = along(point);
        const auto canPass = [&](size_t index) {
            return index < tiles.size() && !tiles[index]->item().isFixed;
        };
        while (canPass(to + 1) && position > spanOf(*tiles[to + 1]).middle()) {
            ++to;
        }
        while (to > 0 && to <= from && canPass(to - 1) && position < spanOf(*tiles[to - 1]).middle()) {
            --to;
        }
    }
    if (to != from) {
        const auto tile = state_->dragged;
        state_->tiles.erase(state_->tiles.begin() + from);
        state_->tiles.insert(state_->tiles.begin() + to, tile);
    }
    if (to != from || isOut != state_->isOut) {
        state_->isOut = isOut;
        arrange(moveDuration);
    }
    animate();
}

void Dock::endDrag(bool cancelled) {
    const auto tile = std::exchange(state_->dragged, nullptr);
    const auto item = tile->item();
    const auto order = [this] {
        std::vector<DockItem> items;
        for (const auto &tile : state_->tiles) {
            if (!tile->isLeaving) {
                items.push_back(tile->item());
            }
        }
        return items;
    };
    const bool leaves = state_->isOut && !cancelled &&
                        across(state_->dragPoint) > metrics().thickness() + edgeGap + removalDistance;
    state_->isOut = false;
    if (leaves) {
        std::erase(state_->tiles, tile);
        finishRemoval();
        state_->removed = tile;
        state_->removedAlpha.set(1);
        state_->removedAlpha.go(0, state_->time, fadeDuration);
    } else {
        state_->dropped = tile;
        state_->dropPoint = {state_->dragPoint.x + state_->grab.x, state_->dragPoint.y + state_->grab.y};
        state_->drop.set(1);
        state_->drop.go(0, state_->time, dropDuration);
    }
    arrange(moveDuration);
    auto items = order();
    const bool moved = items != items_;
    items_ = std::move(items);
    updateHiding();
    if (const auto delegate = delegate_.lock()) {
        if (leaves) {
            delegate->dockDidRemoveItem(*this, item);
        } else if (moved) {
            delegate->dockDidMoveItem(*this, item);
        }
    }
}

void Dock::finishRemoval() {
    if (const auto tile = std::exchange(state_->removed, nullptr)) {
        tile->removeFromSuperview();
    }
}

// Every frame.
bool Dock::advanceAnimations(double timestamp) {
    bool runs = View::advanceAnimations(timestamp);
    state_->time = timestamp;
    for (Ramp *ramp :
         {&state_->labelAlpha,
          &state_->total,
          &state_->magnified,
          &state_->hidden,
          &state_->drop,
          &state_->removedAlpha}) {
        runs |= ramp->advance(timestamp);
    }
    for (const auto &tile : state_->tiles) {
        runs |= tile->slot.advance(timestamp);
        runs |= tile->taken.advance(timestamp);
        runs |= tile->dot.advance(timestamp);
        if (tile->hopStart) {
            if (*tile->hopStart < 0) {
                tile->hopStart = timestamp;
            }
            if (tile->hopsOnce && timestamp - *tile->hopStart >= hopDuration) {
                tile->hopStart.reset();
            } else if (timestamp - *tile->hopStart >= hopDuration) {
                *tile->hopStart += hopDuration * std::floor((timestamp - *tile->hopStart) / hopDuration);
            }
            runs |= tile->hopStart.has_value();
        }
    }
    std::erase_if(state_->tiles, [](const auto &tile) {
        const bool isGone = tile->isLeaving && !tile->taken.isRunning();
        if (isGone) {
            tile->removeFromSuperview();
        }
        return isGone;
    });
    if (!state_->removedAlpha.isRunning()) {
        finishRemoval();
    }
    if (!state_->drop.isRunning()) {
        state_->dropped.reset();
    }
    // The last frame too, which is the one where everything rests.
    place();
    return runs;
}

void Dock::layoutSubviews() {
    place();
}

void Dock::place() {
    View::performWithoutAnimation([this] {
        const double time = state_->time;
        const auto metrics = this->metrics();
        const auto glass = glassFrame();
        state_->glass->setFrame(bounds());
        if (state_->glassSize != glass.size) {
            state_->glassSize = glass.size;
            resolveGlass();
        }
        state_->glass->setShapes({{.rect = glass, .cornerRadius = metrics.cornerRadius}});
        const double slow = traitCollection().accessibilityReduceMotion ? 0 : 1;
        for (const auto &tile : state_->tiles) {
            const auto span = spanOf(*tile);
            const double taken = tile->taken.at(time);
            const double side =
                tile == state_->dragged ? metrics.size : std::max(0.0, span.length - metrics.spacing * taken);
            const double tall = std::max(metrics.place(), span.length) + metrics.across;
            double hop = 0;
            if (tile->hopStart && *tile->hopStart >= 0) {
                const double t = std::clamp((time - *tile->hopStart) / hopDuration, 0.0, 1.0);
                hop = slow * 4 * t * (1 - t) * hopHeight * metrics.size;
            }
            tile->fadeDot(tile->dot.at(time));
            tile->place(span, side, edgeGap + tall / 2, hop, metrics.thickness());
            if (tile == state_->dragged) {
                moveTile(
                    *tile, {state_->dragPoint.x + state_->grab.x, state_->dragPoint.y + state_->grab.y}, 1
                );
                tile->fadeDot(0);
            } else if (tile == state_->dropped) {
                moveTile(*tile, state_->dropPoint, state_->drop.at(time));
            }
        }
        if (state_->removed) {
            state_->removed->setAlpha(state_->removedAlpha.at(time));
        }
        placeLabel();
    });
}

// Takes its picture the given part of the way to a point.
void Dock::moveTile(Tile &tile, lightmorph::Point point, double part) {
    const auto frame = tile.pictureFrame();
    const auto center = tile.center();
    tile.setCenter(
        {center.x + (point.x - frame.origin.x - frame.size.width / 2) * part,
         center.y + (point.y - frame.origin.y - frame.size.height / 2) * part}
    );
}

void Dock::placeLabel() {
    const double alpha = state_->labelAlpha.at(state_->time);
    const auto tile = state_->labeled.lock();
    const auto &label = state_->label;
    label->setHidden(alpha <= 0 || !tile);
    if (label->isHidden()) {
        return;
    }
    label->setAlpha(alpha);
    const auto picture = tile->pictureFrame();
    const double width =
        std::ceil(state_->labelText->sizeThatFits({1000, labelHeight}).width) + 2 * labelInset;
    const double away = labelGap + labelArrow.length;
    const double x = picture.origin.x + picture.size.width / 2;
    const double y = picture.origin.y + picture.size.height / 2;
    switch (edge_) {
        case DockEdge::Left:
            label->setFrame(
                {picture.origin.x + picture.size.width + away, y - labelHeight / 2, width, labelHeight}
            );
            label->pointTo(ScreenEdge::Left, {-labelArrow.length, labelHeight / 2});
            break;
        case DockEdge::Right:
            label->setFrame({picture.origin.x - away - width, y - labelHeight / 2, width, labelHeight});
            label->pointTo(ScreenEdge::Right, {width + labelArrow.length, labelHeight / 2});
            break;
        default:
            // On whole pixels, for its text.
            label->setFrame(
                {std::round(x - width / 2),
                 std::round(picture.origin.y - away - labelHeight),
                 width,
                 labelHeight}
            );
            label->pointTo(ScreenEdge::Bottom, {width / 2, labelHeight + labelArrow.length});
            break;
    }
}

void Dock::resolveGlass() {
    state_->glass->setResolvedGlass(
        detail::glass::ViewGlass{.variant = detail::glass::GlassVariant::Dock}.resolve(
            state_->glassSize, traitCollection()
        )
    );
}

void Dock::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    resolveGlass();
}

void Dock::didMoveToWindow() {
    View::didMoveToWindow();
    animate();
}
} // namespace morphglass
