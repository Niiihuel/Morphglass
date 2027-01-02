//
//  Dock.cpp
//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Morphglass/Views/Dock/Dock.h"
#include "Source/Application/Internal/GlobalState.h"
#include "Source/Glass/GlassGroupView/GlassGroupView.h"
#include "Source/Glass/ViewGlass/ViewGlass.h"
#include "Source/Menus/ContextMenu/Internal/ContextMenuView.h"
#include "Source/Menus/ContextMenuInteraction/Internal/VariableGestureContextMenuInteraction/VariableGestureContextMenuInteraction.h"
#include "Source/Views/Dock/DockBalloon.h"
#include "Source/Views/Dock/DockLayout.h"
#include "Source/Views/Dock/DockMinimize.h"
#include "Source/Views/Dock/DockStackView.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Events/FocusSystem/FocusSystem.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Gestures/LongPressGestureRecognizer/LongPressGestureRecognizer.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/GradientView/GradientView.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Scene/MultiplyColorFilter.h"
#include <algorithm>
#include <array>
#include <cctype>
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
// How long the pointer waits at the edge of the screen for a Dock that is hidden.
constexpr double revealDelay = 0.15;
constexpr double fadeDuration = 0.25;
constexpr double hopDuration = 0.7;
constexpr double hopHeight = 18.0 / 64;
// To call for attention: each jump is half as high as the one before, and they begin again after a rest.
constexpr double callDuration = 2;
constexpr double callHeight = 69.0 / 64;
constexpr std::array callHops{0.51, 0.32, 0.22};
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

// How high an item is at a time of its jumps, for pictures of one point.
double hopAt(DockBounce bounce, double time) {
    const auto arc = [](double t) { return 4 * t * (1 - t); };
    if (bounce == DockBounce::Launch) {
        return hopHeight * arc(std::clamp(time / hopDuration, 0.0, 1.0));
    }
    double height = callHeight;
    for (const double duration : callHops) {
        if (time < duration) {
            return height * arc(time / duration);
        }
        time -= duration;
        height /= 2;
    }
    return 0;
}

constexpr float pressedShade = 0.478F;
constexpr double menuHold = 0.5;
// What an open stack shows in place of its picture, in parts of the picture's side.
constexpr double openSide = 52.0 / 64;
constexpr double openRadius = 12.0 / 64;
constexpr double chevronWidth = 16.0 / 64;
constexpr double chevronHeight = 8.5 / 64;
constexpr double chevronLine = 2.5;
// A minimized view fits in this, and the image of its item is smaller, at its corner.
constexpr double windowSide = 60.0 / 64;
constexpr double windowImage = 19.5 / 64;
constexpr double windowImageOffset = 18.7 / 64;
// What the pointer moves before it drags an item.
constexpr double dragSlop = 4;
// How far from the glass an item that is dropped leaves the Dock.
constexpr double removalDistance = 100;
// The separator starts to size the Dock this much ahead of the pointer.
constexpr double resizeLead = 4;
// Letters that come sooner than this after the last ones go on with them.
constexpr double textDuration = 1;
// What the pointer touches at the edge of the screen for a Dock that is hidden.
constexpr double revealStrip = 2;
// How far over its glass the pointer goes before one that hides leaves.
constexpr double hideMargin = 5;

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
            if (minimized_) {
                minimized_->picture()->layer()->setFilters(filters);
            }
            picture_->layer()->setFilters(std::move(filters));
        }
    }

    const std::shared_ptr<Minimized> &minimized() const {
        return minimized_;
    }

    void setMinimized(std::shared_ptr<Minimized> minimized) {
        minimized_ = std::move(minimized);
        insertSubview(minimized_->picture(), 0);
    }

    // Where a minimized view is, in the Dock.
    lightmorph::Rect windowFrame() const {
        const auto size = minimized_->size();
        const double longest = std::max({1.0, size.width, size.height});
        const double width = size.width / longest * pictureRect_.size.width * windowSide;
        const double height = size.height / longest * pictureRect_.size.height * windowSide;
        const auto picture = pictureFrame();
        return {
            picture.origin.x + (picture.size.width - width) / 2,
            picture.origin.y + (picture.size.height - height) / 2,
            width,
            height
        };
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
        pictureRect_ = {center.x - side / 2, center.y - side / 2, side, side};
        picture_->setFrame(pictureRect_);
        if (minimized_) {
            const double length = side * windowImage;
            const double offset = side * windowImageOffset - length / 2;
            picture_->setFrame({center.x + offset, center.y + offset, length, length});
            picture_->setHidden(!minimized_->showsImage());
            const auto &window = minimized_->picture();
            window->setHidden(!minimized_->isShown());
            window->setCenter(center);
            const double scale =
                std::max(0.001, windowFrame().size.width / std::max(1.0, minimized_->size().width));
            window->setTransform(lightmorph::Transform3D::scale(scale, scale));
        }
        if (open_) {
            const double length = side * openSide;
            open_->setFrame({center.x - length / 2, center.y - length / 2, length, length});
            open_->layer()->setCornerRadius(side * openRadius);
            const lightmorph::Size size{side * chevronWidth, side * chevronHeight};
            chevron_->setFrame(
                {(length - size.width) / 2, (length - size.height) / 2, size.width, size.height}
            );
        }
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
        auto rect = pictureRect_;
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
    DockBounce bounce = DockBounce::Launch;
    bool hopsOnce = false;

    void fadeDot(double alpha) {
        dot_->setAlpha(alpha);
    }

    // Shows that its stack is open.
    void setOpen(bool opens) {
        if (!open_ && opens) {
            open_ = GradientView::create(
                Gradient::linear(
                    Gradient::evenly(
                        {shade(Color::withWhite(0.69F), Color::withWhite(0.37F)),
                         shade(Color::withWhite(0.56F), Color::withWhite(0.21F))}
                    )
                )
            );
            open_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
            open_->setClipsToBounds(true);
            open_->setUserInteractionEnabled(false);
            chevron_ = ShapeView::create(chevronShape(), std::nullopt);
            chevron_->setStroke(Color::label());
            chevron_->setStrokeStyle(
                {.lineWidth = chevronLine,
                 .lineCap = lightmorph::path::LineCap::Round,
                 .lineJoin = lightmorph::path::LineJoin::Round}
            );
            open_->addSubview(chevron_);
            open_->setAlpha(0);
            insertSubview(open_, subviews().size() - 1);
            dock_.place();
        }
        if (open_) {
            View::animate(fadeDuration, [&] {
                open_->setAlpha(opens ? 1 : 0);
                picture_->setAlpha(opens ? 0 : 1);
            });
        }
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
        // The image is as large as when it is magnified, and its edges would be jagged at rest.
        picture_->layer()->setMinificationFilter(lightmorph::ContentFilter::Trilinear);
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
    lightmorph::Rect pictureRect_;
    std::shared_ptr<Minimized> minimized_;
    std::shared_ptr<ImageView> picture_ = std::make_shared<ImageView>();
    std::shared_ptr<View> badge_ = std::make_shared<View>();
    std::shared_ptr<Label> badgeText_ = std::make_shared<Label>();
    std::shared_ptr<View> dot_ = std::make_shared<View>();
    std::shared_ptr<View> line_ = std::make_shared<View>();
    std::shared_ptr<GradientView> open_;
    std::shared_ptr<ShapeView> chevron_;
};

struct Dock::State {
    std::shared_ptr<detail::glass::GlassGroupView> glass;
    detail::Subscription glassTint;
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

    // When a hidden one comes back for a pointer at the edge, below 0 until the first frame.
    std::optional<double> revealTime;

    std::weak_ptr<Tile> focused;
    std::weak_ptr<Tile> lastFocused;
    std::shared_ptr<View> highlight;
    // What was typed to find an item, and when, below 0 until the first frame.
    std::string text;
    double textTime = 0;

    std::weak_ptr<Tile> pressed;
    lightmorph::Point pressPoint;
    // While the separator is dragged, the size less where the pointer was.
    std::optional<double> resizeStart;
    std::shared_ptr<Tile> dragged;
    // Of the middle of the picture to the pointer.
    lightmorph::Point grab;
    lightmorph::Point dragPoint;
    bool isOut = false;
    // Whether it is over what it cannot pass, where it has no place: it goes back to where it was.
    bool isPast = false;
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
    std::weak_ptr<StackView> stack;
    std::weak_ptr<Tile> stackTile;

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
    state_->glassTint = detail::GlobalState::shared().observeGlassTintAmount([this] { resolveGlass(); });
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
    // The edge keeps it where it called it, beside the glass too.
    if (autohides_ && from < revealStrip) {
        return true;
    }
    const double top = metrics().thickness() + edgeGap + (autohides_ ? hideMargin : 0);
    return (from >= 0 && from < top && position >= first && position < last) || tileAt(point);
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
        const bool isGone = tile->isLeaving || (tile == state_->dragged && (state_->isOut || state_->isPast));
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
    const bool holds = !autohides_ || state_->dragged || state_->menus->active.lock() ||
                       state_->stack.lock() || state_->focused.lock();
    const bool waits = !holds && state_->pointer && state_->hidden.to > 0;
    if (!waits) {
        state_->revealTime.reset();
    } else if (!state_->revealTime) {
        state_->revealTime = -1;
    }
    const bool stays = holds || (state_->pointer && !waits);
    state_->hidden.go(stays ? 0 : 1, state_->time, window() ? hideDuration : 0);
    animate();
}

void Dock::bounceItem(const std::string &identifier, bool once, DockBounce bounce) {
    if (const auto tile = state_->tileOf(identifier)) {
        if (!tile->hopStart) {
            tile->hopStart = -1;
            tile->bounce = bounce;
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

bool Dock::leaves() const {
    return state_->isOut && !state_->dragged->item().isRecent &&
           across(state_->dragPoint) > metrics().thickness() + edgeGap + removalDistance;
}

void Dock::updateLabel() {
    const bool isBusy =
        state_->menus->active.lock() || state_->stack.lock() || state_->resizeStart || state_->hidden.to > 0;
    const auto tile = state_->dragged              ? (leaves() ? state_->dragged : nullptr)
                      : !isBusy && state_->pointer ? tileAt(*state_->pointer)
                      : !isBusy                    ? state_->focused.lock()
                                                   : nullptr;
    const auto text = !tile             ? std::string()
                      : state_->dragged ? Localization::text("Remove")
                                        : tile->item().title;
    const bool shows = !text.empty();
    if (shows) {
        state_->labeled = tile;
        state_->labelText->setText(text);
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
        if (tile && tile->item().isSeparator) {
            state_->resizeStart = metrics().size - across(*point);
            updateLabel();
        } else if (tile) {
            state_->pressed = tile;
            state_->pressPoint = *point;
            tile->setDimmed(true);
        }
        return;
    }
    if (state_->resizeStart) {
        const bool ends = isGone(gesture.state());
        if (point && !ends) {
            resize(*state_->resizeStart + across(*point));
        } else if (ends) {
            state_->resizeStart.reset();
            updateLabel();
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

// The keyboard.
std::vector<std::shared_ptr<Dock::Tile>> Dock::focusableTiles() const {
    std::vector<std::shared_ptr<Tile>> result;
    std::ranges::copy_if(state_->tiles, std::back_inserter(result), [](const auto &tile) {
        return !tile->isLeaving && !tile->item().isSeparator;
    });
    return result;
}

std::optional<std::string> Dock::focusedItem() const {
    const auto tile = state_->focused.lock();
    return tile ? std::optional(tile->item().identifier) : std::nullopt;
}

void Dock::focusDidChange(bool focused) {
    View::focusDidChange(focused);
    state_->text.clear();
    if (!focused) {
        focusTile(nullptr);
        return;
    }
    // It goes on from where it was.
    const auto tiles = focusableTiles();
    const auto last = std::ranges::find(tiles, state_->lastFocused.lock());
    focusTile(last != tiles.end() ? *last : tiles.empty() ? nullptr : tiles.front());
}

void Dock::focusTile(const std::shared_ptr<Tile> &tile) {
    if (const auto last = state_->focused.lock()) {
        last->setDimmed(false);
    }
    state_->focused = tile;
    if (tile) {
        state_->lastFocused = tile;
        tile->setDimmed(true);
    }
    updateHiding();
    updateLabel();
}

void Dock::focusByText(const std::string &text) {
    state_->text += text;
    state_->textTime = -1;
    setNeedsAnimationUpdate();
    const auto lowered = [](std::string text) {
        std::ranges::transform(text, text.begin(), [](unsigned char letter) {
            return char(std::tolower(letter));
        });
        return text;
    };
    for (const auto &tile : focusableTiles()) {
        if (lowered(tile->item().title).starts_with(lowered(state_->text))) {
            focusTile(tile);
            return;
        }
    }
}

std::ptrdiff_t Dock::pageFrom(std::ptrdiff_t at, bool isBack) const {
    // The first of each section, and the last of all.
    std::vector<std::ptrdiff_t> stops{0};
    std::ptrdiff_t count = 0;
    for (const auto &tile : state_->tiles) {
        if (tile->item().isSeparator) {
            stops.push_back(count);
        } else if (!tile->isLeaving) {
            ++count;
        }
    }
    stops.push_back(count - 1);
    if (isBack) {
        const auto before =
            std::ranges::find_if(stops.rbegin(), stops.rend(), [at](auto stop) { return stop < at; });
        return before == stops.rend() ? stops.back() : *before;
    }
    const auto after = std::ranges::find_if(stops, [at](auto stop) { return stop > at; });
    return after == stops.end() ? 0 : *after;
}

void Dock::moveItem(const std::shared_ptr<Tile> &tile, int step) {
    auto &tiles = state_->tiles;
    const auto from = std::ranges::find(tiles, tile) - tiles.begin();
    const auto to = from + step;
    if (state_->dragged || to < 0 || to >= std::ssize(tiles)) {
        return;
    }
    const auto item = tile->item();
    const auto other = tiles[size_t(to)]->item();
    if (item.isFixed || other.isFixed || item.isRecent != other.isRecent || tiles[size_t(to)]->isLeaving) {
        return;
    }
    std::swap(tiles[size_t(from)], tiles[size_t(to)]);
    std::iter_swap(
        std::ranges::find(items_, item.identifier, &DockItem::identifier),
        std::ranges::find(items_, other.identifier, &DockItem::identifier)
    );
    arrange(moveDuration);
    updateLabel();
    if (const auto delegate = delegate_.lock()) {
        delegate->dockDidMoveItem(*this, item);
    }
}

bool Dock::handleKeyEvent(const KeyEvent &event) {
    const auto tile = state_->focused.lock();
    if (!event.pressed || !isFocused() || !tile) {
        return View::handleKeyEvent(event);
    }
    const auto tiles = focusableTiles();
    const auto at = std::ranges::find(tiles, tile) - tiles.begin();
    // Past an end is the other.
    const auto go = [&](std::ptrdiff_t index) {
        focusTile(tiles[size_t((index + std::ssize(tiles)) % std::ssize(tiles))]);
    };
    const bool isBack = event.modifiers & Shift;
    const bool isAcross = edge_ == DockEdge::Bottom;
    const Key before = isAcross ? Key::Left : Key::Up;
    const Key after = isAcross ? Key::Right : Key::Down;
    const Key away = isAcross ? Key::Up : edge_ == DockEdge::Left ? Key::Right : Key::Left;
    if (event.key == Key::Tab) {
        go(at + (isBack ? -1 : 1));
    } else if (event.key == before || event.key == after) {
        const int step = event.key == before ? -1 : 1;
        if (event.modifiers & Option) {
            moveItem(tile, step);
        } else {
            go(at + step);
        }
    } else if (event.key == Key::PageUp || event.key == Key::PageDown) {
        go(pageFrom(at, event.key == Key::PageUp));
    } else if (event.key == away) {
        showMenu(tile);
    } else if (event.key == Key::Home) {
        go(0);
    } else if (event.key == Key::End) {
        go(std::ssize(tiles) - 1);
    } else if (event.key == Key::Return || event.key == Key::Space) {
        window()->focusSystem().focus(nullptr);
        select(tile->item().identifier);
    } else if (event.key == Key::Escape) {
        window()->focusSystem().focus(nullptr);
    } else if (!event.characters.empty() && !(event.modifiers & (ControlModifier | Command))) {
        focusByText(event.characters);
    } else {
        return View::handleKeyEvent(event);
    }
    return true;
}

void Dock::resize(double size) {
    const double before = tileSize_;
    // It steps back to where it was only with the pointer.
    setTileSize(std::round(fittingSize(size + resizeLead, state_->total.to, length())));
    if (const auto delegate = delegate_.lock(); delegate && tileSize_ != before) {
        delegate->dockDidChangeTileSize(*this);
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

ScreenEdge Dock::screenEdge() const {
    return edge_ == DockEdge::Bottom ? ScreenEdge::Bottom
           : edge_ == DockEdge::Left ? ScreenEdge::Left
                                     : ScreenEdge::Right;
}

void Dock::showMenu(const std::string &identifier) {
    if (!state_->menus->active.lock() && showMenu(state_->tileOf(identifier))) {
        // The press that asked for it does not select too.
        state_->pressed.reset();
    }
}

bool Dock::showMenu(const std::shared_ptr<Tile> &tile) {
    const auto delegate = delegate_.lock();
    return tile && delegate && showMenu(tile, delegate->dockMenuForItem(*this, tile->item()), true);
}

bool Dock::showMenu(const std::shared_ptr<Tile> &tile, const std::shared_ptr<Menu> &menu, bool dims) {
    const auto host = window();
    if (!host || !menu || menu->children().empty()) {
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
    source.arrowEdge = screenEdge();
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
            // The keyboard leaves with the menu that it opened.
            if (const auto window = self->window(); window && self->state_->focused.lock()) {
                window->focusSystem().focus(nullptr);
            }
            // The pointer may be anywhere by now: the next time it moves tells.
            self->pointerMoved(std::nullopt);
            if (const auto delegate = self->delegate_.lock()) {
                delegate->dockDidDismiss(*self);
            }
        }
    });
    tile->setDimmed(dims);
    state_->menus->active = view;
    updateLabel();
    host->addSubview(view);
    view->setFrame(host->bounds());
    view->present(true);
    return true;
}

void Dock::showStack(const std::string &identifier, DockStack stack) {
    const auto tile = state_->tileOf(identifier);
    const auto host = window();
    const auto shown = state_->stack.lock();
    const bool isShown = shown && state_->stackTile.lock() == tile;
    dismissStack();
    if (!tile || !host || isShown) {
        return;
    }
    const auto weak = std::weak_ptr(std::static_pointer_cast<Dock>(shared_from_this()));
    const auto tell = [weak, item = tile->item(), items = stack.items](const std::string &chosen) {
        const auto self = weak.lock();
        const auto delegate = self ? self->delegate_.lock() : nullptr;
        if (!delegate) {
            return;
        }
        const auto found = std::ranges::find(items, chosen, &DockStackItem::identifier);
        if (found == items.end()) {
            delegate->dockDidOpenStack(*self, item);
        } else {
            delegate->dockDidSelectStackItem(*self, item, *found);
        }
    };
    if (stack.style == DockStackStyle::List) {
        std::vector<std::shared_ptr<MenuElement>> rows;
        for (const auto &item : stack.items) {
            rows.push_back(
                Action::create(
                    item.title,
                    item.image ? item.image->withRenderingMode(ImageRenderingMode::AlwaysOriginal) : nullptr,
                    {},
                    [tell, item](Action &) { tell(item.identifier); }
                )
            );
        }
        std::vector<std::shared_ptr<MenuElement>> sections{
            Menu::create("", nullptr, {}, MenuOptions::DisplayInline, std::move(rows))
        };
        std::vector<std::shared_ptr<MenuElement>> last;
        if (stack.options) {
            last.push_back(stack.options);
        }
        if (stack.openTitle) {
            last.push_back(Action::create(stack.openTitle(0), [tell](Action &) { tell({}); }));
        }
        if (!last.empty()) {
            sections.push_back(Menu::create("", nullptr, {}, MenuOptions::DisplayInline, std::move(last)));
        }
        showMenu(tile, Menu::create(std::move(sections)), false);
        return;
    }
    // Its bounds may have changed since its last frame.
    place();
    const auto picture = tile->pictureFrame();
    const auto glass = glassFrame();
    const auto origin = convertPointToView(
        {picture.origin.x + picture.size.width / 2, picture.origin.y + picture.size.height / 2}, host
    );
    const auto end = convertPointToView(
        {edge_ == DockEdge::Left ? glass.origin.x + glass.size.width : glass.origin.x, glass.origin.y}, host
    );
    if (!origin || !end) {
        return;
    }
    const auto view = std::make_shared<StackView>(
        std::move(stack), StackView::Handlers{.selected = tell, .closes = [weak, item = std::weak_ptr(tile)] {
                                                  if (const auto tile = item.lock()) {
                                                      tile->setOpen(false);
                                                  }
                                                  if (const auto self = weak.lock()) {
                                                      self->state_->stack.reset();
                                                      self->updateHiding();
                                                      if (const auto delegate = self->delegate_.lock()) {
                                                          delegate->dockDidDismiss(*self);
                                                      }
                                                  }
                                              }}
    );
    view->install();
    host->addSubview(view);
    view->setFrame(host->bounds());
    view->open(screenEdge(), *origin, edge_ == DockEdge::Bottom ? end->y : end->x, metrics().size);
    state_->stack = view;
    state_->stackTile = tile;
    tile->setOpen(true);
    updateLabel();
}

void Dock::dismissStack() {
    if (const auto stack = state_->stack.lock()) {
        stack->close();
    }
}

void Dock::minimize(const std::shared_ptr<View> &view, DockItem item, std::function<void()> completion) {
    if (!view || state_->tileOf(item.identifier)) {
        return;
    }
    auto items = items_;
    auto place = items.end();
    for (auto next = items.begin(); next != items.end(); ++next) {
        const auto tile = state_->tileOf(next->identifier);
        if (next->isSeparator || (tile && tile->minimized())) {
            place = std::next(next);
        }
    }
    const auto identifier = item.identifier;
    item.isFixed = true;
    items.insert(place, std::move(item));
    setItems(std::move(items));
    const auto minimized = std::make_shared<Minimized>(view, minimizeEffect_);
    state_->tileOf(identifier)->setMinimized(minimized);
    minimized->start(false, std::move(completion));
    animate();
}

void Dock::restore(const std::string &identifier, std::function<void()> completion) {
    const auto tile = state_->tileOf(identifier);
    if (!tile || !tile->minimized()) {
        return;
    }
    tile->minimized()->start(true, std::move(completion));
    auto items = items_;
    std::erase_if(items, [&](const auto &item) { return item.identifier == identifier; });
    setItems(std::move(items));
}

// Dragging.
void Dock::beginDrag(const std::shared_ptr<Tile> &tile) {
    const auto frame = tile->pictureFrame();
    state_->dragged = tile;
    state_->pressed.reset();
    state_->isOut = state_->isPast = false;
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
    bool isPast = false;
    if (!isOut) {
        const double position = along(point);
        // The separator before those that are not kept, which only they pass.
        std::shared_ptr<Tile> gate;
        const bool isRecent = state_->dragged->item().isRecent;
        if (isRecent) {
            for (const auto &item : items_) {
                if (item.isSeparator) {
                    gate = state_->tileOf(item.identifier);
                } else if (item.identifier == state_->dragged->item().identifier) {
                    break;
                }
            }
        }
        const auto canPass = [&](size_t index) {
            return index < tiles.size() && (!tiles[index]->item().isFixed || tiles[index] == gate);
        };
        while (canPass(to + 1) && position > spanOf(*tiles[to + 1]).middle()) {
            ++to;
        }
        while (to > 0 && to <= from && canPass(to - 1) && position < spanOf(*tiles[to - 1]).middle()) {
            --to;
        }
        const auto separates = [&](size_t index) {
            return index < tiles.size() && tiles[index]->item().isSeparator;
        };
        if (isRecent) {
            const size_t place = std::ranges::find(tiles, gate) - tiles.begin();
            isPast = !gate || (from > place ? to > place : to >= place);
        } else {
            isPast = (separates(to + 1) && position > spanOf(*tiles[to + 1]).middle()) ||
                     (to > 0 && separates(to - 1) && position < spanOf(*tiles[to - 1]).middle());
        }
    }
    if (to != from) {
        const auto tile = state_->dragged;
        state_->tiles.erase(state_->tiles.begin() + from);
        state_->tiles.insert(state_->tiles.begin() + to, tile);
    }
    if (to != from || isOut != state_->isOut || isPast != state_->isPast) {
        state_->isOut = isOut;
        state_->isPast = isPast;
        arrange(moveDuration);
    }
    updateLabel();
}

void Dock::endDrag(bool cancelled) {
    const bool isRemoved = !cancelled && this->leaves();
    const auto tile = std::exchange(state_->dragged, nullptr);
    auto item = tile->item();
    const auto order = [this] {
        std::vector<DockItem> items;
        for (const auto &tile : state_->tiles) {
            if (!tile->isLeaving) {
                items.push_back(tile->item());
            }
        }
        return items;
    };
    // One that runs stays where it was until it ends.
    const bool leaves = isRemoved && !item.isRunning;
    const bool isKept = item.isRecent && !cancelled && !state_->isPast && !state_->isOut;
    if (isKept) {
        item.isRecent = false;
        tile->setItem(item);
    } else if (!leaves && (state_->isPast || isRemoved || item.isRecent)) {
        std::ranges::stable_sort(state_->tiles, {}, [this](const auto &tile) {
            return std::ranges::find(items_, tile->item().identifier, &DockItem::identifier) - items_.begin();
        });
    }
    state_->isOut = state_->isPast = false;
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
    updateLabel();
    auto items = order();
    const bool moved = items != items_;
    items_ = std::move(items);
    updateHiding();
    if (const auto delegate = delegate_.lock()) {
        if (isRemoved) {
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
    if (auto &reveal = state_->revealTime) {
        if (*reveal < 0) {
            *reveal = timestamp + revealDelay;
        } else if (timestamp >= *reveal) {
            reveal.reset();
            state_->hidden.go(0, timestamp, hideDuration);
            updateLabel();
        }
        runs = true;
    }
    if (!state_->text.empty()) {
        if (state_->textTime < 0) {
            state_->textTime = timestamp;
        } else if (timestamp - state_->textTime >= textDuration) {
            state_->text.clear();
        }
        runs = true;
    }
    for (const auto &tile : state_->tiles) {
        runs |= tile->slot.advance(timestamp);
        runs |= tile->taken.advance(timestamp);
        runs |= tile->dot.advance(timestamp);
        if (tile->hopStart) {
            if (*tile->hopStart < 0) {
                tile->hopStart = timestamp;
            }
            const double round = tile->bounce == DockBounce::Launch ? hopDuration : callDuration;
            if (const double rounds = std::floor((timestamp - *tile->hopStart) / round); rounds >= 1) {
                if (tile->hopsOnce) {
                    tile->hopStart.reset();
                } else {
                    *tile->hopStart += round * rounds;
                }
            }
            runs |= tile->hopStart.has_value();
        }
    }
    std::erase_if(state_->tiles, [](const auto &tile) {
        const bool isGone = tile->isLeaving && !tile->taken.isRunning() &&
                            !(tile->minimized() && tile->minimized()->isMoving());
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
    // After the Dock, whose items they follow. What a completion does may change them.
    for (const auto &tile : std::vector(state_->tiles)) {
        if (const auto &minimized = tile->minimized(); minimized && minimized->isMoving()) {
            if (!minimized->advance(timestamp, *this, tile->windowFrame(), edge_)) {
                setNeedsLayout();
            }
            runs = true;
        }
    }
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
                hop = slow * hopAt(tile->bounce, time - *tile->hopStart) * metrics.size;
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
    if (const auto delegate = delegate_.lock()) {
        delegate->dockDidLayout(*this);
    }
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
    // On whole points, for its text. Only over a Dock at the bottom does it have an arrow.
    if (edge_ == DockEdge::Bottom) {
        label->setFrame(
            {std::round(x - width / 2), std::round(picture.origin.y - away - labelHeight), width, labelHeight}
        );
        label->pointTo(ScreenEdge::Bottom, lightmorph::Point{width / 2, labelHeight + labelArrow.length});
        return;
    }
    const double start = edge_ == DockEdge::Left ? picture.origin.x + picture.size.width + away
                                                 : picture.origin.x - away - width;
    label->setFrame({std::round(start), std::round(y - labelHeight / 2), width, labelHeight});
    label->pointTo(screenEdge(), std::nullopt);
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
