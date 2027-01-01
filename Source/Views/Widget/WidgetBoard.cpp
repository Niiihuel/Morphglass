//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Morphglass/Views/Widget/WidgetBoard.h"
#include "Source/Views/Widget/WidgetBoardLayout.h"
#include "Source/Views/Widget/WidgetBadge.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/ContextMenuConfiguration/ContextMenuConfiguration.h"
#include "Morphglass/Menus/ContextMenuInteraction/ContextMenuInteraction.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Morphglass/Views/Widget/WidgetView.h"
#include <algorithm>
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

const char *nameOf(WidgetFamily family) {
    switch (family) {
        case WidgetFamily::Small:
            return "Small";
        case WidgetFamily::Medium:
            return "Medium";
        case WidgetFamily::Large:
            return "Large";
        default:
            return "Extra Large";
    }
}

lightmorph::Rect frameOf(const WidgetPlacement &placement) {
    const auto size = sizeOfWidget(placement.family);
    return {placement.origin.x, placement.origin.y, size.width, size.height};
}
} // namespace

void WidgetBoardDelegate::widgetBoardWantsGallery(WidgetBoard &board) {
    board.setEditing(true);
}

// A widget with the button that removes it, and what the pointer does to it.
class WidgetBoard::Item final : public View, public ContextMenuInteractionDelegate {
    public:
    Item(WidgetBoard &board, const Widget &widget, const WidgetPlacement &placement)
        : board_(board), identifier_(placement.identifier),
          view_(WidgetView::create(widget, placement.family)) {}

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

    // From where it was pressed, also what the pointer moved before that was a drag.
    lightmorph::Point moved(const PanGestureRecognizer &gesture) const {
        const auto point = gesture.locationInView().value_or(pressPoint_);
        return {point.x - pressPoint_.x, point.y - pressPoint_.y};
    }

    const std::shared_ptr<WidgetView> &view() const {
        return view_;
    }

    void setEditing(bool editing) {
        badge_->setHidden(!editing);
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

    protected:
    void layoutSubviews() override {
        view_->setFrame(bounds());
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
        board_.dragged(*this, gesture);
    }

    std::shared_ptr<Menu> makeMenu() {
        const auto *placement = board_.placementOf(identifier_);
        if (!placement) {
            return nullptr;
        }
        const auto row = [&](const std::string &title, auto perform) {
            return Action::create(title, [weak = weak_from_this(), perform](Action &) {
                if (const auto self = std::static_pointer_cast<Item>(weak.lock())) {
                    perform(self->board_, self->identifier_);
                }
            });
        };
        std::vector<std::shared_ptr<MenuElement>> sizes;
        for (const auto family : view_->widget().families) {
            const auto size =
                row(Localization::text(nameOf(family)),
                    [family](WidgetBoard &board, const std::string &identifier) {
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
        if (sizes.size() > 1) {
            sections.push_back(section(Localization::text("Size"), std::move(sizes)));
        }
        sections.push_back(
            section("", {row(Localization::text("Remove Widget"), [](auto &board, auto &identifier) {
                        board.removeWidget(identifier);
                    })})
        );
        sections.push_back(section("", {row(Localization::text("Edit Widgets…"), [](auto &board, auto &) {
                                       if (const auto delegate = board.delegate_.lock()) {
                                           delegate->widgetBoardWantsGallery(board);
                                       } else {
                                           board.setEditing(true);
                                       }
                                   })}));
        return Menu::create(std::move(sections));
    }

    // It owns this.
    WidgetBoard &board_;
    std::string identifier_;
    std::shared_ptr<WidgetView> view_;
    std::shared_ptr<Badge> badge_;
    // In the window.
    lightmorph::Point pressPoint_;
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
}

void WidgetBoard::setPlacements(std::vector<WidgetPlacement> placements) {
    if (placements_ != placements) {
        placements_ = std::move(placements);
        updateItems();
    }
}

void WidgetBoard::updateItems() {
    std::vector<std::shared_ptr<Item>> items;
    for (const auto &placement : placements_) {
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
        item->setFrame(frameOf(placement));
        items.push_back(std::move(item));
    }
    for (const auto &item : items_) {
        if (std::ranges::find(items, item) == items.end()) {
            item->removeFromSuperview();
        }
    }
    items_ = std::move(items);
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
    const auto found = std::ranges::find(placements_, identifier, &WidgetPlacement::identifier);
    return found == placements_.end() ? nullptr : &*found;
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
    size_t number = placements_.size() + 1;
    while (placementOf(std::to_string(number))) {
        ++number;
    }
    placements_.push_back({std::to_string(number), kind, family, places.front().origin});
    updateItems();
    return std::to_string(number);
}

void WidgetBoard::removeWidget(const std::string &identifier) {
    if (std::erase_if(placements_, [&](const auto &item) { return item.identifier == identifier; }) > 0) {
        updateItems();
        changed();
    }
}

bool WidgetBoard::resizeWidget(const std::string &identifier, WidgetFamily family) {
    auto *placement = placementOf(identifier);
    if (!placement || placement->family == family) {
        return false;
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
    return std::ranges::any_of(items_, [&](const auto &item) {
        return item->pointInside({point.x - item->frame().origin.x, point.y - item->frame().origin.y});
    });
}

void WidgetBoard::dragged(Item &item, PanGestureRecognizer &gesture) {
    auto *placement = placementOf(item.identifier());
    if (!placement) {
        return;
    }
    const auto moved = item.moved(gesture);
    auto frame = frameOf(*placement);
    frame.origin.x += moved.x;
    frame.origin.y += moved.y;
    const auto result = landing(frame, frames(item.identifier()), area());
    switch (gesture.state()) {
        case GestureState::Began:
            insertSubview(item.shared_from_this(), subviews().size() - 1);
            [[fallthrough]];
        case GestureState::Changed:
            item.setFrame(frame);
            showOutline(result && result->isPlace ? std::optional(result->frame) : std::nullopt);
            break;
        case GestureState::Ended:
        case GestureState::Cancelled:
        case GestureState::Failed: {
            showOutline(std::nullopt);
            const auto before = placement->origin;
            if (gesture.state() == GestureState::Ended && result) {
                placement->origin = result->frame.origin;
            }
            const auto target = frameOf(*placement);
            const auto view = item.shared_from_this();
            View::animate(landDuration, [view, target] { view->setFrame(target); });
            if (placement->origin != before) {
                changed();
            }
            break;
        }
        default:
            break;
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
} // namespace morphglass
