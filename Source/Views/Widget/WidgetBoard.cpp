//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Morphglass/Views/Widget/WidgetBoard.h"
#include "Source/Views/Widget/WidgetBoardLayout.h"
#include "Source/Menus/ContextMenu/Internal/ContextMenuView.h"
#include "Source/Views/Widget/WidgetBadge.h"
#include "Source/Views/Widget/WidgetGallery.h"
#include "Source/Views/Widget/WidgetPanel.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/ContextMenuConfiguration/ContextMenuConfiguration.h"
#include "Morphglass/Menus/ContextMenuInteraction/ContextMenuInteraction.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/GradientView/GradientView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/NotificationList/NotificationList.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/Views/Widget/WidgetView.h"
#include "Morphglass/VisualEffects/BlurEffect.h"
#include "Scene/BlurFilter.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace morphglass {
using namespace detail::widget;

namespace {
// Measured on macOS 27.
constexpr double landDuration = 0.2;
constexpr double outlineDuration = 0.15;
// Around the place where a widget will go.
constexpr double outlineGap = 2;
constexpr double outlineWidth = 3;
constexpr float outlineOpacity = 0.4F;
constexpr double outlineRadius = 27.5 + outlineGap + outlineWidth;
constexpr double dragSlop = 4;
// Of the spring that moves the gallery.
constexpr double galleryDuration = 0.68;
// How it comes back after a widget that was already there is dragged.
constexpr double galleryReturnDelay = 0.65;
constexpr double galleryReturnDuration = 0.25;
// The notification center: its column, its spring, and what darkens the desktop behind it.
constexpr double columnWidth = 2 * place - gap;
constexpr double centerDuration = 0.35;
constexpr double centerBounce = 0.15;
constexpr double shadeBlur = 32;
// How far from the lower edge what darkens the desktop ends while widgets are edited.
constexpr double editedShadeEnd = 76;
constexpr double hazeBlur = 2;
constexpr double shadeOpacity = 0.21;
constexpr double partDuration = 0.52;
constexpr double copyDuration = 0.3;
// Of what shows where the dragged one would go.
constexpr float copyOpacity = 0.18F;
constexpr double panelDuration = 0.25;
constexpr double buttonHeight = 24;
constexpr double buttonGap = 8;
constexpr double buttonTextSize = 11;
constexpr double buttonInset = 10;
// How far under the top of its line a label puts its text, next to Apple's.
constexpr double buttonTextShift = 1;
constexpr float buttonTextAlpha = 0.55F;
// From the button that removes the notifications to the widgets.
constexpr double notificationsGap = 10;
// Of the two ends of a column that scrolls, under the menu bar and over the Dock.
constexpr double topFade = gap;
constexpr double edgeFade = 50;
constexpr double doneOverhang = 12;
constexpr double clearMenuGap = 3;
constexpr double hintTop = 136;
constexpr double hintHeight = 76;
constexpr double hintTextSize = 15;
// What a center with nothing in it says, in the middle of all up to the screen's edge.
constexpr double emptyHeight = 64;
constexpr double emptyTop = 30;
constexpr double emptyTextHeight = 17;
constexpr double emptyTextSize = 14;

lightmorph::Rect frameOf(const WidgetPlacement &placement) {
    const auto size = sizeOfWidget(placement.family);
    return {placement.origin.x, placement.origin.y, size.width, size.height};
}

std::shared_ptr<VisualEffectView> makeHaze(std::optional<std::string> backdropGroup) {
    const auto haze = std::make_shared<VisualEffectView>(
        BlurEffect::effectWithBlurRadius(hazeBlur), std::move(backdropGroup)
    );
    haze->setUserInteractionEnabled(false);
    return haze;
}
} // namespace

void WidgetBoardDelegate::widgetBoardWantsGallery(WidgetBoard &board) {
    board.showGallery();
}

// A widget with the button that removes it, and what the pointer does to it.
class WidgetBoard::Item final : public View, public ContextMenuInteractionDelegate {
    public:
    Item(WidgetBoard &board, const Widget &widget, const WidgetPlacement &placement)
        : board_(board), identifier_(placement.identifier),
          view_(WidgetView::create(widget, placement.family, false, placement.identifier)) {}

    void install() {
        addSubview(view_);
        const auto self = std::static_pointer_cast<Item>(shared_from_this());
        const auto tap = std::make_shared<TapGestureRecognizer>();
        // The controls of the content take their own.
        tap->setShouldReceive([weak = std::weak_ptr(self)](const PointerEvent &event) {
            const auto item = weak.lock();
            const auto host = item ? item->window() : nullptr;
            const auto point = host ? host->convertPointToView(event.location, item) : std::nullopt;
            auto view = point ? item->hitTest(*point) : nullptr;
            while (view && view != item && !std::dynamic_pointer_cast<Control>(view)) {
                view = view->superview();
            }
            return view == item;
        });
        tap->addTarget(self, &Item::tapped);
        addGestureRecognizer(tap);
        const auto pan = std::make_shared<PanGestureRecognizer>();
        pan->setHysteresis(dragSlop);
        pan->setShouldReceive([weak = std::weak_ptr(self)](const PointerEvent &event) {
            if (const auto item = weak.lock(); item && event.phase == PointerPhase::Began) {
                item->pressPoint_ = event.location;
            }
            return true;
        });
        pan->addTarget(self, &Item::panned);
        addGestureRecognizer(pan);
        addInteraction(std::make_shared<ContextMenuInteraction>(self));
        badge_ = Badge::create(Badge::Kind::Remove);
        badge_->addAction(
            [weak = std::weak_ptr(self)](const auto &) {
                if (const auto item = weak.lock()) {
                    item->board_.removeWidget(item->identifier_);
                }
            },
            ControlEvent::TouchUpInside
        );
        badge_->setHidden(true);
        addSubview(badge_);
    }

    const std::string &identifier() const {
        return identifier_;
    }

    const std::shared_ptr<WidgetView> &view() const {
        return view_;
    }

    void setEditing(bool editing) {
        badge_->setHidden(!editing);
    }

    // From its size in the gallery, without leaving the pointer.
    void grow(double scale) {
        const auto size = bounds().size;
        auto small = lightmorph::Transform3D::scale(scale, scale);
        // Around its corner, and not its middle.
        small.m41 = -size.width * (1 - scale) / 2;
        small.m42 = -size.height * (1 - scale) / 2;
        view_->setTransform(small);
        View::animate(landDuration, [view = view_] { view->setTransform({}); });
    }

    bool pointInside(lightmorph::Point point) const override {
        return View::pointInside(point) ||
               (!badge_->isHidden() &&
                badge_->pointInside(convertPointToView(point, badge_).value_or(point)));
    }

    std::shared_ptr<ContextMenuConfiguration>
    configurationForMenuAtLocation(ContextMenuInteraction &, lightmorph::Point) override {
        return ContextMenuConfiguration::create(
            identifier_, [weak = weak_from_this()](const auto &) -> std::shared_ptr<Menu> {
                const auto self = std::static_pointer_cast<Item>(weak.lock());
                return self ? self->makeMenu() : nullptr;
            }
        );
    }

    void willDisplayMenu(ContextMenuInteraction &, const ContextMenuConfiguration &) override {
        if (const auto delegate = board_.delegate_.lock()) {
            delegate->widgetBoardWillShowMenu(board_);
        }
    }

    void willEnd(ContextMenuInteraction &, const ContextMenuConfiguration &) override {
        if (const auto delegate = board_.delegate_.lock()) {
            delegate->widgetBoardWillEndMenu(board_);
        }
    }

    protected:
    void layoutSubviews() override {
        view_->setBounds(bounds());
        view_->setCenter({bounds().size.width / 2, bounds().size.height / 2});
        badge_->setFrame({-Badge::overhang, -Badge::overhang, Badge::side, Badge::side});
    }

    private:
    void tapped(TapGestureRecognizer &) {
        const auto delegate = board_.delegate_.lock();
        if (const auto *placement = board_.placementOf(identifier_);
            placement && delegate && !board_.editing_) {
            delegate->widgetBoardDidSelect(board_, WidgetPlacement(*placement));
        }
    }

    void panned(PanGestureRecognizer &gesture) {
        if (board_.placementOf(identifier_)) {
            const auto point = gesture.locationInView().value_or(pressPoint_);
            if (gesture.state() == GestureState::Began) {
                pressFrame_ = board_.frameOnBoard(*this);
            }
            auto frame = pressFrame_;
            // From where it was pressed, also what the pointer moved before that was a drag.
            frame.origin.x += point.x - pressPoint_.x;
            frame.origin.y += point.y - pressPoint_.y;
            const auto host = board_.window();
            if (const auto place =
                    host ? host->convertPointToView(point, board_.shared_from_this()) : std::nullopt) {
                board_.keepGalleryAside(*place, gesture.state());
            }
            board_.drag(*this, frame, gesture.state());
        }
    }

    std::shared_ptr<Menu> makeMenu() {
        const auto *placement = board_.placementOf(identifier_);
        if (!placement) {
            return nullptr;
        }
        const auto row = [&](const std::string &title, auto perform) {
            return Action::create(title, [weak = weak_from_this(), perform](Action &) {
                // An open menu can outlive the board.
                if (const auto self = std::static_pointer_cast<Item>(weak.lock());
                    self && self->superview()) {
                    perform(self->board_, self->identifier_);
                }
            });
        };
        std::vector<std::shared_ptr<MenuElement>> sizes;
        for (const auto family : view_->widget().families) {
            if (family == WidgetFamily::ExtraLarge && board_.isInCenter(identifier_)) {
                continue;
            }
            const auto size =
                row(nameOf(family), [family](WidgetBoard &board, const std::string &identifier) {
                    if (board.resizeWidget(identifier, family)) {
                        board.changed();
                    }
                });
            size->setState(family == placement->family ? MenuElementState::On : MenuElementState::Off);
            sizes.push_back(size);
        }
        const auto section = [](std::string title, std::vector<std::shared_ptr<MenuElement>> rows) {
            return Menu::create(std::move(title), nullptr, {}, MenuOptions::DisplayInline, std::move(rows));
        };
        std::vector<std::shared_ptr<MenuElement>> sections;
        if (view_->widget().makeConfiguration) {
            sections.push_back(section(
                "",
                {row(
                    Localization::text("Edit “%1”…", {view_->widget().name}),
                    [](auto &board, auto &identifier) { board.configureWidget(identifier); }
                )}
            ));
        }
        if (sizes.size() > 1) {
            sections.push_back(section(Localization::text("Size"), std::move(sizes)));
        }
        sections.push_back(
            section("", {row(Localization::text("Remove Widget"), [](auto &board, auto &identifier) {
                        board.removeWidget(identifier);
                    })})
        );
        sections.push_back(section("", {row(Localization::text("Edit Widgets…"), [](auto &board, auto &) {
                                       board.wantGallery();
                                   })}));
        return Menu::create(std::move(sections));
    }

    // It owns this.
    WidgetBoard &board_;
    std::string identifier_;
    std::shared_ptr<WidgetView> view_;
    std::shared_ptr<Badge> badge_;
    // In the window, and where it was on the board.
    lightmorph::Point pressPoint_;
    lightmorph::Rect pressFrame_;
};

WidgetBoard::WidgetBoard(std::vector<Widget> widgets) : widgets_(std::move(widgets)) {}

WidgetBoard::~WidgetBoard() = default;

std::shared_ptr<WidgetBoard>
WidgetBoard::create(std::vector<Widget> widgets, std::vector<WidgetPlacement> placements) {
    const auto board = std::shared_ptr<WidgetBoard>(new WidgetBoard(std::move(widgets)));
    board->install();
    board->setPlacements(std::move(placements));
    return board;
}

void WidgetBoard::install() {
    outline_ = ShapeView::create(Shape::roundedRectangle(outlineRadius), std::nullopt);
    outline_->setStroke(Color(lightmorph::Color{1, 1, 1, outlineOpacity}));
    outline_->setStrokeStyle({.lineWidth = outlineWidth, .isInside = true});
    outline_->layer()->setShadowOpacity(0.6F);
    outline_->layer()->setShadowRadius(9);
    outline_->layer()->setShadowOffset({0, 0});
    outline_->setUserInteractionEnabled(false);
    outline_->setAlpha(0);
    addSubview(outline_);
    installCenter();
}

void WidgetBoard::setWidgets(std::vector<Widget> widgets) {
    widgets_ = std::move(widgets);
    for (const auto &item : std::exchange(items_, {})) {
        item->removeFromSuperview();
    }
    updateItems();
}

void WidgetBoard::setPlacements(std::vector<WidgetPlacement> placements) {
    if (placements_ != placements) {
        placements_ = std::move(placements);
        updateItems();
    }
}

void WidgetBoard::setCenterWidgets(std::vector<WidgetPlacement> widgets) {
    if (centerWidgets_ != widgets) {
        centerWidgets_ = std::move(widgets);
        updateItems();
    }
}

void WidgetBoard::updateItems() {
    std::vector<std::shared_ptr<Item>> items;
    auto all = placements_;
    all.insert(all.end(), centerWidgets_.begin(), centerWidgets_.end());
    for (const auto &placement : all) {
        const auto widget = std::ranges::find(widgets_, placement.kind, &Widget::kind);
        if (widget == widgets_.end()) {
            continue;
        }
        const auto old = std::ranges::find_if(items_, [&](const auto &item) {
            return item->identifier() == placement.identifier &&
                   item->view()->widget().kind == placement.kind;
        });
        auto item = old == items_.end() ? std::make_shared<Item>(*this, *widget, placement) : *old;
        if (old == items_.end()) {
            item->install();
            item->setEditing(editing_);
            item->view()->setRenderingMode(
                dimmed_ ? WidgetRenderingMode::Accented : WidgetRenderingMode::FullColor
            );
            addSubview(item);
        }
        item->view()->setFamily(placement.family);
        if (placement.identifier != dragged_ && !isInCenter(placement.identifier)) {
            item->setFrame(frameOf(placement));
        }
        items.push_back(std::move(item));
    }
    for (const auto &item : items_) {
        if (std::ranges::find(items, item) == items.end()) {
            item->removeFromSuperview();
        }
    }
    items_ = std::move(items);
    arrange();
    placeCenter();
}

lightmorph::Rect WidgetBoard::area() const {
    const auto insets = safeAreaInsets();
    const auto size = bounds().size;
    return {
        insets.left + gap,
        insets.top + gap,
        size.width - insets.left - insets.right - 2 * gap,
        size.height - insets.top - insets.bottom - 2 * gap
    };
}

std::vector<lightmorph::Rect> WidgetBoard::frames(const std::string &without) const {
    std::vector<lightmorph::Rect> result;
    for (const auto &placement : placements_) {
        if (placement.identifier != without) {
            result.push_back(frameOf(placement));
        }
    }
    return result;
}

WidgetPlacement *WidgetBoard::placementOf(const std::string &identifier) {
    for (auto *list : {&placements_, &centerWidgets_}) {
        const auto found = std::ranges::find(*list, identifier, &WidgetPlacement::identifier);
        if (found != list->end()) {
            return &*found;
        }
    }
    return nullptr;
}

void WidgetBoard::changed() {
    if (const auto delegate = delegate_.lock()) {
        delegate->widgetBoardDidChange(*this);
    }
}

std::optional<std::string>
WidgetBoard::addWidget(const std::string &kind, WidgetFamily family, lightmorph::Point point) {
    const auto size = sizeOfWidget(family);
    const auto places = freePlaces({point.x, point.y, size.width, size.height}, frames(), area());
    if (places.empty() || std::ranges::find(widgets_, kind, &Widget::kind) == widgets_.end()) {
        return std::nullopt;
    }
    auto identifier = nextIdentifier();
    placements_.push_back({identifier, kind, family, places.front().origin});
    updateItems();
    return identifier;
}

std::string WidgetBoard::nextIdentifier() const {
    size_t number = placements_.size() + centerWidgets_.size() + 1;
    const auto isTaken = [&](const auto &item) { return item.identifier == std::to_string(number); };
    while (std::ranges::any_of(placements_, isTaken) || std::ranges::any_of(centerWidgets_, isTaken)) {
        ++number;
    }
    return std::to_string(number);
}

void WidgetBoard::removeWidget(const std::string &identifier) {
    const auto isIt = [&](const auto &item) { return item.identifier == identifier; };
    if (std::erase_if(placements_, isIt) + std::erase_if(centerWidgets_, isIt) > 0) {
        updateItems();
        changed();
    }
}

bool WidgetBoard::resizeWidget(const std::string &identifier, WidgetFamily family) {
    auto *placement = placementOf(identifier);
    if (!placement || placement->family == family) {
        return false;
    }
    if (isInCenter(identifier)) {
        if (family == WidgetFamily::ExtraLarge) {
            return false;
        }
        placement->family = family;
        updateItems();
        return true;
    }
    const auto size = sizeOfWidget(family);
    const lightmorph::Rect wanted{placement->origin.x, placement->origin.y, size.width, size.height};
    const auto result = landing(wanted, frames(identifier), area());
    if (!result) {
        return false;
    }
    placement->family = family;
    placement->origin = result->frame.origin;
    updateItems();
    return true;
}

void WidgetBoard::reloadWidgets(const std::string &kind) {
    for (const auto &item : items_) {
        if (item->view()->widget().kind == kind) {
            item->view()->reload();
        }
    }
}

void WidgetBoard::setEditing(bool editing) {
    editing_ = editing;
    for (const auto &item : items_) {
        item->setEditing(editing);
    }
    placeCenter();
}

void WidgetBoard::setDimmed(bool dimmed) {
    dimmed_ = dimmed;
    for (const auto &item : items_) {
        item->view()->setRenderingMode(
            dimmed ? WidgetRenderingMode::Accented : WidgetRenderingMode::FullColor
        );
    }
}

std::shared_ptr<WidgetView> WidgetBoard::viewOfWidget(const std::string &identifier) const {
    const auto found = std::ranges::find(items_, identifier, &Item::identifier);
    return found == items_.end() ? nullptr : (*found)->view();
}

bool WidgetBoard::pointInside(lightmorph::Point point) const {
    if (gallery_ && point.y >= gallery_->frame().origin.y &&
        std::abs(point.x - gallery_->center().x) <= gallery_->bounds().size.width / 2) {
        return true;
    }
    if (panel_ &&
        panel_->pointInside({point.x - panel_->frame().origin.x, point.y - panel_->frame().origin.y})) {
        return true;
    }
    // A press beside the center dismisses it.
    if (showsCenter_ && (!editing_ || point.x >= centerCorner().x)) {
        return View::pointInside(point);
    }
    return std::ranges::any_of(items_, [&](const auto &item) {
        return item->superview().get() == this &&
               item->pointInside({point.x - item->frame().origin.x, point.y - item->frame().origin.y});
    });
}

void WidgetBoard::drag(Item &item, lightmorph::Rect frame, GestureState state) {
    const auto identifier = item.identifier();
    const auto *found = placementOf(identifier);
    if (!found) {
        return;
    }
    auto placement = *found;
    const bool begins = state == GestureState::Began && dragged_ != identifier;
    // Unless it is edited, the center gives way to what is done on the desktop.
    if (begins && showsCenter_ && !editing_ && !isInCenter(identifier)) {
        dismissCenter();
    }
    const auto corner = centerCorner();
    const bool isOverCenter = showsCenter_ && placement.family != WidgetFamily::ExtraLarge &&
                              frame.origin.x + frame.size.width / 2 >= corner.x;
    const auto result = hasDesktop_ ? landing(frame, frames(identifier), area()) : std::nullopt;
    if (state == GestureState::Began || state == GestureState::Changed) {
        const auto hole = isOverCenter ? std::optional(columnIndex(
                                             centerFamilies(false),
                                             {frame.origin.x + frame.size.width / 2 - corner.x,
                                              frame.origin.y + frame.size.height / 2 - corner.y +
                                                  column_->contentOffset().y - notificationsHeight()}
                                         ))
                                       : std::nullopt;
        if (std::exchange(dragged_, identifier) != identifier) {
            item.setEditing(false);
            arrange();
        }
        item.setFrame(frame);
        if (std::exchange(hole_, hole) != hole || begins) {
            // It is at once in the new place, and fades from the one before.
            if (const auto old = std::exchange(copy_, nullptr)) {
                View::animateSpring(
                    copyDuration,
                    0,
                    0,
                    0,
                    {},
                    [old] { old->setAlpha(0); },
                    [old](bool) { old->removeFromSuperview(); }
                );
            }
            if (hole) {
                copy_ = WidgetView::create(item.view()->widget(), placement.family, false, identifier);
                copy_->setUserInteractionEnabled(false);
                copy_->setAlpha(copyOpacity);
                column_->insertSubview(copy_, 0);
            }
            View::animateSpring(partDuration, 0, 0, 0, {}, [this] { placeCenter(); }, {});
        }
        showOutline(!isOverCenter && result && result->isPlace ? std::optional(result->frame) : std::nullopt);
        return;
    }
    if (state != GestureState::Ended && state != GestureState::Cancelled && state != GestureState::Failed) {
        return;
    }
    showOutline(std::nullopt);
    if (copy_) {
        std::exchange(copy_, nullptr)->removeFromSuperview();
    }
    dragged_.clear();
    const auto hole = std::exchange(hole_, std::nullopt);
    const bool isNew = adding_ == identifier;
    adding_.clear();
    const auto isIt = [&](const auto &other) { return other.identifier == identifier; };
    const auto before = std::pair(placements_, centerWidgets_);
    if (state != GestureState::Ended || (!isOverCenter && !result)) {
        // It goes back to where it was.
        if (isNew) {
            std::erase_if(placements_, isIt);
        }
    } else if (isOverCenter) {
        std::erase_if(placements_, isIt);
        std::erase_if(centerWidgets_, isIt);
        const auto index = std::min(hole.value_or(centerWidgets_.size()), centerWidgets_.size());
        centerWidgets_.insert(centerWidgets_.begin() + std::ptrdiff_t(index), placement);
    } else {
        placement.origin = result->frame.origin;
        if (std::erase_if(centerWidgets_, isIt) > 0) {
            placements_.push_back(placement);
        } else {
            *placementOf(identifier) = placement;
        }
    }
    View::animate(
        landDuration,
        [this] { updateItems(); },
        [weak = weak_from_this(), identifier](bool) {
            if (const auto self = std::static_pointer_cast<WidgetBoard>(weak.lock())) {
                const auto landed = std::ranges::find(self->items_, identifier, &Item::identifier);
                if (landed != self->items_.end() && self->dragged_ != identifier) {
                    (*landed)->setEditing(self->editing_);
                }
            }
        }
    );
    if (before != std::pair(placements_, centerWidgets_) || (isNew && placementOf(identifier))) {
        changed();
    }
}

void WidgetBoard::showOutline(std::optional<lightmorph::Rect> frame) {
    if (frame) {
        constexpr double outset = outlineGap + outlineWidth;
        outline_->setFrame(
            {frame->origin.x - outset,
             frame->origin.y - outset,
             frame->size.width + 2 * outset,
             frame->size.height + 2 * outset}
        );
        outline_->setAlpha(1);
    } else if (outline_->alpha() > 0) {
        View::animate(outlineDuration, [outline = outline_] { outline->setAlpha(0); });
    }
}

void WidgetBoard::showGallery() {
    setEditing(true);
    if (!gallery_) {
        const auto weak = weak_from_this();
        const auto locked = [weak] { return std::static_pointer_cast<WidgetBoard>(weak.lock()); };
        gallery_ = Gallery::create(
            widgets_,
            suggestions_,
            {.chosen =
                 [locked](const GalleryPick &pick) {
                     const auto self = locked();
                     if (!self) {
                         return;
                     }
                     if (self->showsCenter_ && pick.family != WidgetFamily::ExtraLarge) {
                         self->centerWidgets_.push_back(
                             {self->nextIdentifier(), pick.widget.kind, pick.family, {}}
                         );
                         self->updateItems();
                         const auto added = std::ranges::find(
                             self->items_, self->centerWidgets_.back().identifier, &Item::identifier
                         );
                         if (added != self->items_.end()) {
                             self->column_->scrollRectToVisible((*added)->frame(), true);
                         }
                         self->changed();
                     } else if (self->addWidget(pick.widget.kind, pick.family)) {
                         self->changed();
                     }
                 },
             .dragged =
                 [locked](const GalleryPick &pick, GestureState state) {
                     if (const auto self = locked()) {
                         self->dragFromGallery(pick, state);
                     }
                 },
             .done =
                 [locked] {
                     if (const auto self = locked()) {
                         self->dismissGallery();
                     }
                 },
             .introductionClosed = showsIntroduction_ ? std::function<void()>([locked] {
                 const auto self = locked();
                 if (!self) {
                     return;
                 }
                 self->showsIntroduction_ = false;
                 if (const auto delegate = self->delegate_.lock()) {
                     delegate->widgetBoardDidCloseIntroduction(*self);
                 }
             })
                                                      : nullptr,
             .hasDesktop = hasDesktop_}
        );
        addSubview(gallery_);
        View::performWithoutAnimation([this] { placeGallery(); });
        becomeFirstResponder();
    }
    gallery_->setUserInteractionEnabled(true);
    slideGallery(true);
}

void WidgetBoard::dismissGallery() {
    if (gallery_) {
        gallery_->setUserInteractionEnabled(false);
        setEditing(false);
        slideGallery(false);
    }
}

void WidgetBoard::keepGalleryAside(lightmorph::Point point, GestureState state) {
    if (!gallery_ || !galleryRises_) {
        return;
    }
    const auto frame = gallery_->frame();
    if (state == GestureState::Began || state == GestureState::Changed) {
        if (point.x >= frame.origin.x && point.x < frame.origin.x + frame.size.width &&
            point.y >= frame.origin.y) {
            View::performWithoutAnimation([this] { gallery_->setAlpha(0); });
        }
    } else if (gallery_->alpha() < 1) {
        View::animate(
            galleryReturnDuration, galleryReturnDelay, AnimationCurve::EaseInOut, [gallery = gallery_] {
                gallery->setAlpha(1);
            }
        );
    }
}

void WidgetBoard::dragFromGallery(const GalleryPick &pick, GestureState state) {
    const auto host = window();
    const auto point = host ? host->convertPointToView(pick.point, shared_from_this()) : std::nullopt;
    if (!point) {
        return;
    }
    const auto size = sizeOfWidget(pick.family);
    const lightmorph::Rect frame{point->x - pick.grab.x, point->y - pick.grab.y, size.width, size.height};
    if (state == GestureState::Began) {
        adding_ = dragged_ = nextIdentifier();
        placements_.push_back({adding_, pick.widget.kind, pick.family, frame.origin});
        updateItems();
        slideGallery(false);
    }
    const auto found = std::ranges::find(items_, adding_, &Item::identifier);
    if (found == items_.end()) {
        return;
    }
    const auto item = *found;
    if (state == GestureState::Began) {
        item->setEditing(false);
        item->grow(pick.scale);
        arrange();
    }
    drag(*item, frame, state);
    if (state != GestureState::Began && state != GestureState::Changed) {
        slideGallery(true);
    }
}

void WidgetBoard::configureWidget(const std::string &identifier) {
    endConfiguration();
    const auto item = std::ranges::find(items_, identifier, &Item::identifier);
    if (item == items_.end() || !(*item)->view()->widget().makeConfiguration) {
        return;
    }
    configured_ = identifier;
    panel_ = makePanel((*item)->view()->widget(), identifier, [weak = weak_from_this()] {
        if (const auto self = std::static_pointer_cast<WidgetBoard>(weak.lock())) {
            self->endConfiguration();
        }
    });
    // From the corner of the widget, as far as it fits.
    const auto corner = frameOnBoard(**item).origin;
    const auto whole = area();
    const auto fit = [](double wanted, double start, double room) {
        return std::max(start, std::min(wanted, start + room));
    };
    panel_->setFrame(
        {fit(corner.x + gap, whole.origin.x, whole.size.width - panelSize.width),
         fit(corner.y + gap, whole.origin.y, whole.size.height - panelSize.height),
         panelSize.width,
         panelSize.height}
    );
    addSubview(panel_);
    becomeFirstResponder();
    View::performWithoutAnimation([this] { panel_->setAlpha(0); });
    View::animate(panelDuration, 0, AnimationCurve::EaseOut, [this] { panel_->setAlpha(1); });
}

void WidgetBoard::endConfiguration() {
    const auto panel = std::exchange(panel_, nullptr);
    if (!panel) {
        return;
    }
    panel->setUserInteractionEnabled(false);
    View::animate(
        panelDuration,
        0,
        AnimationCurve::EaseOut,
        [panel] { panel->setAlpha(0); },
        [panel](bool) { panel->removeFromSuperview(); }
    );
    if (const auto view = viewOfWidget(std::exchange(configured_, {}))) {
        view->reload();
    }
}

bool WidgetBoard::handleKeyEvent(const KeyEvent &event) {
    if (panel_ && event.key == Key::Escape && event.pressed) {
        endConfiguration();
        return true;
    }
    if (gallery_ && event.key == Key::Escape && event.pressed) {
        dismissGallery();
        return true;
    }
    if (showsCenter_ && event.key == Key::Escape && event.pressed) {
        dismissCenter();
        return true;
    }
    return View::handleKeyEvent(event);
}

void WidgetBoard::layoutSubviews() {
    View::layoutSubviews();
    placeGallery();
    placeCenter();
}

void WidgetBoard::slideGallery(bool shows) {
    galleryRises_ = shows;
    View::animateSpring(
        traitCollection().accessibilityReduceMotion ? 0 : galleryDuration,
        0,
        0,
        0,
        {},
        [this] { placeGallery(); },
        [weak = weak_from_this()](bool) {
            const auto self = std::static_pointer_cast<WidgetBoard>(weak.lock());
            // While one of its widgets is dragged it waits below.
            if (self && self->gallery_ && !self->galleryRises_ && self->adding_.empty()) {
                self->gallery_->removeFromSuperview();
                self->gallery_.reset();
                if (const auto delegate = self->delegate_.lock()) {
                    delegate->widgetBoardDidDismissGallery(*self);
                }
            }
        }
    );
}

void WidgetBoard::placeGallery() {
    if (!gallery_) {
        return;
    }
    const auto size = bounds().size;
    const double width = std::min(Gallery::size.width, size.width);
    const double height = std::min(Gallery::size.height, size.height * 2 / 3);
    double left = std::round((size.width - width) / 2);
    if (showsCenter_) {
        left = std::max(0.0, std::min(left, centerCorner().x - gap - width));
    }
    gallery_->setFrame({left, size.height - (galleryRises_ ? height : 0), width, height});
}

void WidgetBoard::didMoveToWindow() {
    View::didMoveToWindow();
    const auto host = window();
    const auto group = host ? host->backdropGroupName() : std::nullopt;
    if (std::exchange(hazeGroup_, group) != group) {
        const auto haze = makeHaze(group);
        haze->setHidden(haze_->isHidden());
        haze_->setMask(nullptr);
        haze->setMask(hazeMask_);
        insertSubview(haze, 0);
        std::exchange(haze_, haze)->removeFromSuperview();
        arrange();
        placeCenter();
    }
}

void WidgetBoard::installCenter() {
    const auto weak = weak_from_this();
    const auto soft = [] {
        const auto view = std::make_shared<View>();
        view->setUserInteractionEnabled(false);
        view->setBackgroundColor(Color::black());
        const auto blur = std::make_shared<lightmorph::BlurFilter>();
        blur->setRadius(shadeBlur);
        view->layer()->setFilters({blur});
        return view;
    };
    shade_ = soft();
    haze_ = makeHaze(std::nullopt);
    hazeMask_ = std::make_shared<View>();
    hazeShape_ = soft();
    hazeMask_->addSubview(hazeShape_);
    haze_->setMask(hazeMask_);
    center_ = std::make_shared<View>();
    fade_ = GradientView::create(Gradient::linear(Gradient::evenly({Color::black(), Color::black()})));
    notifications_ = NotificationList::create();
    notifications_->heightDidChange_ = [weak] {
        if (const auto self = std::static_pointer_cast<WidgetBoard>(weak.lock())) {
            self->placeCenter();
        }
    };
    column_ = std::make_shared<ScrollView>();
    column_->setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
    column_->setShowsVerticalScrollIndicator(false);
    hint_ = std::make_shared<View>();
    hint_->setUserInteractionEnabled(false);
    const auto white = Color(lightmorph::Color{1, 1, 1, 0.85F});
    const auto sign = makeSign(white);
    sign->setTransform(lightmorph::Transform3D::scale(1.55, 1.55));
    sign->setCenter({columnWidth / 2, 12});
    hint_->addSubview(sign);
    hintText_ = std::make_shared<Label>();
    hintText_->setText(Localization::text("Drag widgets here to add them to Notification Center"));
    hintText_->setFont(Font::systemFont(hintTextSize, FontWeight::Semibold));
    hintText_->setTextColor(white);
    hintText_->setTextAlignment(TextAlignment::Center);
    hintText_->setNumberOfLines(0);
    hint_->addSubview(hintText_);
    empty_ = std::make_shared<Label>();
    empty_->setText(Localization::text("No recent notifications"));
    empty_->setFont(Font::systemFont(emptyTextSize, FontWeight::Bold));
    empty_->setTextColor(Color(lightmorph::Color{1, 1, 1, 0.85F}));
    empty_->setTextAlignment(TextAlignment::Center);
    empty_->layer()->setShadowOpacity(0.3F);
    empty_->layer()->setShadowRadius(2);
    empty_->layer()->setShadowOffset({0, 1});
    const auto button = [&](const std::string &title, const char *symbol, void (*perform)(WidgetBoard &)) {
        auto configuration = ButtonConfiguration::glass();
        configuration.contentInsets = {2 * buttonTextShift, buttonInset, 0, buttonInset + 1};
        configuration.titleFont = Font::systemFont(buttonTextSize);
        configuration.foregroundColor = Color::label().withAlphaComponent(buttonTextAlpha);
        if (symbol) {
            configuration.contentInsets = {2 * buttonTextShift, 0, 0, 0};
            configuration.image = Image::systemNamed(
                symbol, ImageSymbolConfiguration::withPointSize(buttonTextSize - 1, ImageSymbolWeight::Medium)
            );
        } else {
            configuration.title = title;
        }
        const auto result = std::make_shared<Button>(ButtonType::System);
        result->setConfiguration(configuration);
        result->setAccessibilityLabel(title);
        result->addAction(
            [weak, perform](const auto &) {
                if (const auto self = std::static_pointer_cast<WidgetBoard>(weak.lock())) {
                    perform(*self);
                }
            },
            ControlEvent::TouchUpInside
        );
        return result;
    };
    edit_ = button(Localization::text("Edit Widgets"), nullptr, [](auto &board) { board.wantGallery(); });
    clear_ = button(Localization::text("Clear Notifications…"), "xmark", [](auto &board) {
        board.showClearMenu();
    });
    done_ = button(Localization::text("Done"), nullptr, [](auto &board) { board.dismissGallery(); });
    const auto tap = std::make_shared<TapGestureRecognizer>();
    // Beside the column, and not what it has.
    tap->setShouldReceive([weak](const PointerEvent &event) {
        const auto self = std::static_pointer_cast<WidgetBoard>(weak.lock());
        const auto host = self ? self->window() : nullptr;
        const auto point = host ? host->convertPointToView(event.location, self) : std::nullopt;
        return point && self->showsCenter_ && !self->editing_ && point->x < self->centerCorner().x;
    });
    tap->addTarget(std::static_pointer_cast<WidgetBoard>(shared_from_this()), &WidgetBoard::tappedBeside);
    addGestureRecognizer(tap);
    for (const auto &view : std::initializer_list<std::shared_ptr<View>>{haze_, shade_, center_, done_}) {
        view->setHidden(true);
        addSubview(view);
    }
    center_->addSubview(column_);
    for (const auto &view :
         std::initializer_list<std::shared_ptr<View>>{notifications_, hint_, empty_, edit_, clear_}) {
        column_->addSubview(view);
    }
}

void WidgetBoard::showClearMenu() {
    const auto host = window();
    const auto corner =
        host ? clear_->convertPointToView({0, buttonHeight + clearMenuGap}, host) : std::nullopt;
    if (!corner) {
        return;
    }
    detail::contextMenu::ContextMenuSource source;
    source.attachmentPoint = *corner;
    source.groupRect = source.itemRect = {corner->x, corner->y, 0, 0};
    source.sender = shared_from_this();
    source.rightToLeft = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const auto menu = Menu::create({Action::create(
        Localization::text("Clear All Notifications"), [weak = weak_from_this()](const auto &) {
            if (const auto self = std::static_pointer_cast<WidgetBoard>(weak.lock())) {
                self->notifications_->dismiss([](const auto &) { return true; });
            }
        }
    )});
    const auto view = std::make_shared<detail::contextMenu::ContextMenuView>(menu, std::move(source));
    host->addSubview(view);
    view->setFrame(host->bounds());
    view->present(true);
}

void WidgetBoard::tappedBeside(TapGestureRecognizer &) {
    dismissCenter();
}

void WidgetBoard::wantGallery() {
    if (const auto delegate = delegate_.lock()) {
        delegate->widgetBoardWantsGallery(*this);
    } else {
        showGallery();
    }
}

bool WidgetBoard::isInCenter(const std::string &identifier) const {
    return std::ranges::find(centerWidgets_, identifier, &WidgetPlacement::identifier) !=
           centerWidgets_.end();
}

lightmorph::Point WidgetBoard::centerCorner() const {
    const auto whole = area();
    return {whole.origin.x + whole.size.width - columnWidth, whole.origin.y};
}

lightmorph::Rect WidgetBoard::frameOnBoard(const Item &item) const {
    const auto board = std::const_pointer_cast<View>(shared_from_this());
    const auto parent = item.superview();
    const auto frame = item.frame();
    const auto origin = parent ? parent->convertPointToView(frame.origin, board) : std::nullopt;
    const auto point = origin.value_or(frame.origin);
    return {point.x, point.y, frame.size.width, frame.size.height};
}

std::vector<WidgetFamily> WidgetBoard::centerFamilies(bool withHole) const {
    std::vector<WidgetFamily> result;
    std::optional<WidgetFamily> family;
    for (const auto *list : {&placements_, &centerWidgets_}) {
        for (const auto &placement : *list) {
            if (placement.identifier == dragged_) {
                family = placement.family;
            } else if (list == &centerWidgets_) {
                result.push_back(placement.family);
            }
        }
    }
    if (withHole && hole_ && family) {
        result.insert(result.begin() + std::ptrdiff_t(std::min(*hole_, result.size())), *family);
    }
    return result;
}

double WidgetBoard::notificationsHeight() const {
    const double height = editing_ ? 0 : notifications_->sizeThatFits({}).height;
    if (height == 0) {
        return 0;
    }
    return height + (notifications_->showsClear_ ? notificationsGap : gap);
}

void WidgetBoard::placeCenter() {
    const auto corner = centerCorner();
    const double away = showsCenter_ ? 0 : columnWidth + gap;
    const auto places = columnPlaces(centerFamilies(true));
    notifications_->setShowsClearButton(!places.empty());
    notifications_->setAlpha(editing_ ? 0 : 1);
    notifications_->setUserInteractionEnabled(!editing_);
    notifications_->setFrame({gap, gap, columnWidth, notifications_->sizeThatFits({}).height});
    const double top = notificationsHeight();
    size_t index = 0;
    const bool hasNotifications = !notifications_->items().empty();
    const bool isBare = places.empty() && !hasNotifications;
    double bottom = isBare && !editing_ ? emptyHeight + gap : top;
    for (const auto &frame : places) {
        bottom = std::max(bottom, top + frame.origin.y + frame.size.height + gap);
    }
    if (copy_ && hole_ && *hole_ < places.size()) {
        const auto frame = places[*hole_];
        View::performWithoutAnimation([&] {
            copy_->setFrame(
                {gap + frame.origin.x, gap + top + frame.origin.y, frame.size.width, frame.size.height}
            );
        });
    }
    for (const auto &placement : centerWidgets_) {
        if (placement.identifier == dragged_) {
            continue;
        }
        index += hole_ && index == *hole_ ? 1 : 0;
        const auto frame = places[index++];
        const auto item = std::ranges::find(items_, placement.identifier, &Item::identifier);
        if (item != items_.end()) {
            (*item)->setFrame(
                {gap + frame.origin.x, gap + top + frame.origin.y, frame.size.width, frame.size.height}
            );
        }
    }
    const auto insets = safeAreaInsets();
    const double width = columnWidth + 2 * gap;
    const double height = std::max(0.0, bounds().size.height - insets.top - insets.bottom);
    center_->setFrame({corner.x - gap + away, insets.top, width, height});
    column_->setFrame(center_->bounds());
    column_->setContentSize({width, gap + bottom + buttonHeight});
    const bool isTaller = column_->contentSize().height > height && height > topFade + edgeFade;
    if (isTaller) {
        Gradient::Stops stops;
        constexpr int steps = 8;
        for (int step = 0; step <= steps; ++step) {
            const double way = double(step) / steps;
            stops.push_back(
                {Color(lightmorph::Color{0, 0, 0, float(way * way * (3 - 2 * way))}), topFade * way / height}
            );
        }
        for (int step = 0; step <= steps; ++step) {
            const double way = double(step) / steps;
            const auto shade = float(1 - way * way * (3 - 2 * way));
            stops.push_back({Color(lightmorph::Color{0, 0, 0, shade}), 1 - edgeFade * (1 - way) / height});
        }
        fade_->setGradient(Gradient::linear(std::move(stops)));
        fade_->setFrame(center_->bounds());
    }
    center_->setMask(isTaller ? fade_ : nullptr);
    const bool isEmpty = places.empty();
    shade_->setAlpha(showsCenter_ ? shadeOpacity : 0);
    const lightmorph::Rect shade{
        corner.x - gap,
        insets.top,
        width,
        editing_ ? bounds().size.height - insets.top - insets.bottom - editedShadeEnd
                 : std::min(gap + bottom + buttonHeight, height - edgeFade / 2)
    };
    shade_->setFrame(shade);
    haze_->setAlpha(showsCenter_ ? 1 : 0);
    haze_->setFrame(bounds());
    hazeMask_->setFrame(bounds());
    hazeShape_->setFrame(shade);
    hint_->setAlpha(editing_ && isEmpty ? 1 : 0);
    hint_->setFrame({gap, gap + hintTop, columnWidth, hintHeight});
    hintText_->setFrame({40, 34, columnWidth - 80, 42});
    const double editWidth = std::ceil(edit_->sizeThatFits({}).width);
    const double left = (width - editWidth - (hasNotifications ? buttonGap + buttonHeight : 0)) / 2;
    edit_->setFrame({left, gap + bottom, editWidth, buttonHeight});
    clear_->setFrame({left + editWidth + buttonGap, gap + bottom, buttonHeight, buttonHeight});
    const double doneWidth = std::ceil(done_->sizeThatFits({}).width);
    done_->setFrame(
        {corner.x + away + (columnWidth - doneWidth) / 2,
         bounds().size.height - std::max(insets.bottom - doneOverhang, gap) - buttonHeight,
         doneWidth,
         buttonHeight}
    );
    edit_->setAlpha(editing_ ? 0 : 1);
    clear_->setAlpha(editing_ || !hasNotifications ? 0 : 1);
    empty_->setAlpha(isBare && !editing_ ? 1 : 0);
    empty_->setFrame({gap, gap + emptyTop, columnWidth + gap, emptyTextHeight});
    done_->setAlpha(editing_ ? 1 : 0);
}

void WidgetBoard::arrange() {
    std::vector<std::shared_ptr<View>> order{outline_};
    std::shared_ptr<View> top;
    for (const auto &item : items_) {
        const bool isDragged = item->identifier() == dragged_;
        const bool isInColumn = !isDragged && isInCenter(item->identifier());
        const auto parent = isInColumn ? std::static_pointer_cast<View>(column_) : shared_from_this();
        if (item->superview() != parent) {
            // It stays where it is seen.
            const auto frame = frameOnBoard(*item);
            const auto origin = convertPointToView(frame.origin, parent).value_or(frame.origin);
            parent->addSubview(item);
            View::performWithoutAnimation([&] {
                item->setFrame({origin.x, origin.y, frame.size.width, frame.size.height});
            });
        }
        if (isDragged) {
            top = item;
        } else if (!isInColumn) {
            order.push_back(item);
        }
    }
    for (const auto &view :
         std::initializer_list<std::shared_ptr<View>>{haze_, shade_, center_, done_, top, panel_, gallery_}) {
        if (view) {
            order.push_back(view);
        }
    }
    for (size_t index = 0; index < order.size(); ++index) {
        if (subviews()[index] != order[index]) {
            insertSubview(order[index], index);
        }
    }
}

void WidgetBoard::showCenter() {
    if (!showsCenter_) {
        hideCenter(false);
        showsCenter_ = true;
        if (closed_) {
            // It opens with its groups together.
            notifications_->expanded_.clear();
            notifications_->setSeenDate(closed_);
        }
        becomeFirstResponder();
        slideCenter();
    }
}

void WidgetBoard::dismissCenter() {
    if (showsCenter_) {
        dismissGallery();
        showsCenter_ = false;
        closed_ = NotificationItem::Date::clock::now();
        if (const auto delegate = delegate_.lock()) {
            delegate->widgetBoardWillDismissCenter(*this);
        }
        slideCenter();
    }
}

void WidgetBoard::hideCenter(bool hides) {
    for (const auto &view : std::initializer_list<std::shared_ptr<View>>{haze_, shade_, center_, done_}) {
        view->setHidden(hides);
    }
}

void WidgetBoard::slideCenter() {
    View::animateSpring(
        traitCollection().accessibilityReduceMotion ? 0 : centerDuration,
        centerBounce,
        0,
        0,
        {},
        [this] {
            placeCenter();
            placeGallery();
        },
        [weak = weak_from_this()](bool) {
            if (const auto self = std::static_pointer_cast<WidgetBoard>(weak.lock())) {
                self->hideCenter(!self->showsCenter_);
                const auto delegate = self->showsCenter_ ? nullptr : self->delegate_.lock();
                if (delegate) {
                    delegate->widgetBoardDidDismissCenter(*self);
                }
            }
        }
    );
}
} // namespace morphglass
