//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Charts/Chart.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Source/Charts/Internal/ChartOptions.h"
#include "Source/Charts/Internal/ChartPlan.h"
#include "Source/Charts/Internal/ChartPlot.h"
#include "Source/Charts/Internal/Moments.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Gestures/LongPressGestureRecognizer/LongPressGestureRecognizer.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <stdexcept>

namespace morphglass {
namespace {
constexpr double selectionDelay = 0.1;
// An annotation over the plot goes out of it, and only the sides cut what scrolls.
constexpr double scrollMargin = 40;

bool isActive(const GestureRecognizer &gesture) {
    return gesture.state() == GestureState::Began || gesture.state() == GestureState::Changed;
}

// Stops the plot at the values that the chart was told to.
class PlotScrolling final : public ScrollViewDelegate {
    public:
    std::function<void()> didScroll;
    std::function<lightmorph::Point(lightmorph::Point)> aligned;

    void scrollViewDidScroll(ScrollView &) override {
        didScroll();
    }

    void scrollViewWillEndDragging(ScrollView &, lightmorph::Point, lightmorph::Point &target) override {
        target = aligned(target);
    }
};
} // namespace

struct Chart::State {
    detail::ChartOptions options;
    std::optional<detail::ChartPlan> plan;
    // The axes, and the plot when it does not scroll.
    std::shared_ptr<detail::ChartPlot> still;
    // The plot that scrolls, with the axis that goes along with it.
    std::shared_ptr<ScrollView> scroll;
    std::shared_ptr<detail::ChartPlot> moving;
    std::shared_ptr<PlotScrolling> scrolling;
    std::optional<Plottable> position;
    std::function<void(const Plottable &)> positionHandler;
    std::optional<double> alignment;
    std::optional<CalendarUnit> alignmentUnit;
    std::function<void(const Plottable &)> xSelection;
    std::function<void(const Plottable &)> ySelection;
    std::function<void(const Plottable &, const Plottable &)> rangeSelection;
    std::function<void(std::optional<double>)> angleSelection;
    // What was told last, to tell only what changes.
    Plottable selectedX;
    Plottable selectedY;
    std::pair<Plottable, Plottable> selectedRange;
    std::optional<double> selectedAngle;
    std::vector<std::shared_ptr<GestureRecognizer>> gestures;
    // The chart moves the plot, and nobody else.
    bool isPlacing = false;
    std::vector<std::shared_ptr<View>> annotations;
    // While it plans: how far a value of an axis goes.
    std::function<double(const detail::ChartItem &)> travel;
    // What the application gave for a legend.
    std::shared_ptr<View> legend;
    bool needsPlan = true;
    lightmorph::Size size;
};

Chart::Chart() : state_(std::make_unique<State>()) {}

Chart::~Chart() = default;

std::shared_ptr<Chart> Chart::create(std::vector<ChartMark> marks) {
    const std::shared_ptr<Chart> chart(new Chart());
    chart->state_->still = detail::ChartPlot::create();
    chart->addSubview(chart->state_->still);
    chart->setMarks(std::move(marks));
    return chart;
}

template <typename Value> void Chart::change(Value detail::ChartOptions::*option, Value value) {
    state_->options.*option = std::move(value);
    setNeedsPlan();
}

void Chart::setMarks(std::vector<ChartMark> marks) {
    marks_ = std::move(marks);
    setNeedsPlan();
}

void Chart::setXScale(ChartScale scale) {
    change(&detail::ChartOptions::xScale, std::move(scale));
}

void Chart::setYScale(ChartScale scale) {
    change(&detail::ChartOptions::yScale, std::move(scale));
}

void Chart::setForegroundStyleScale(std::vector<Paint> styles, std::vector<Plottable> domain) {
    state_->options.styleDomain = std::move(domain);
    change(&detail::ChartOptions::styles, std::move(styles));
}

void Chart::setSymbolScale(std::vector<ChartSymbol> symbols, std::vector<Plottable> domain) {
    state_->options.symbolDomain = std::move(domain);
    change(&detail::ChartOptions::symbols, std::move(symbols));
}

void Chart::setLineStyleScale(std::vector<StrokeStyle> styles, std::vector<Plottable> domain) {
    state_->options.lineDomain = std::move(domain);
    change(&detail::ChartOptions::lines, std::move(styles));
}

void Chart::setSymbolSizeScale(double smallest, double largest) {
    change(&detail::ChartOptions::symbolSizes, std::optional(std::pair(smallest, largest)));
}

void Chart::setXAxis(std::optional<std::vector<AxisMarks>> marks) {
    change(&detail::ChartOptions::xAxis, std::move(marks));
}

void Chart::setYAxis(std::optional<std::vector<AxisMarks>> marks) {
    change(&detail::ChartOptions::yAxis, std::move(marks));
}

void Chart::setXAxisLabels(std::vector<ChartAxisLabel> labels) {
    change(&detail::ChartOptions::xLabels, std::move(labels));
}

void Chart::setYAxisLabels(std::vector<ChartAxisLabel> labels) {
    change(&detail::ChartOptions::yLabels, std::move(labels));
}

void Chart::setLegend(ChartLegend legend) {
    change(&detail::ChartOptions::legend, std::move(legend));
}

void Chart::setPlotStyle(ChartPlotStyle style) {
    change(&detail::ChartOptions::plotStyle, std::move(style));
}

void Chart::setXVisibleDomain(std::optional<double> visible) {
    change(&detail::ChartOptions::visibleX, visible);
}

void Chart::setYVisibleDomain(std::optional<double> visible) {
    change(&detail::ChartOptions::visibleY, visible);
}

void Chart::setNeedsPlan() {
    state_->needsPlan = true;
    setNeedsLayout();
    // What changes in an animation goes from what it was before.
    if (state_->plan && detail::ViewAnimationState::currentAnimationDuration() > 0) {
        makePlan();
    }
}

const detail::ChartPlan &Chart::plan() const {
    if (state_->needsPlan || !state_->plan) {
        const_cast<Chart *>(this)->makePlan();
    }
    return *state_->plan;
}

void Chart::makePlan() {
    const auto size = bounds().size;
    state_->needsPlan = false;
    state_->size = size;

    // Where the values were before.
    struct Places {
        detail::PositionScale x;
        detail::PositionScale y;
        lightmorph::Rect plot;
    };

    std::optional<Places> last;
    if (state_->plan) {
        last = {state_->plan->x, state_->plan->y, state_->plan->plot};
    }
    state_->options.background =
        backgroundColor() == Color::clear() ? Color::systemBackground() : backgroundColor();
    state_->plan.emplace(marks_, state_->options, size, traitCollection());
    auto &plan = *state_->plan;
    state_->travel = [&](const detail::ChartItem &item) {
        const auto place = [&](const detail::PositionScale &scale, const lightmorph::Rect &plot) {
            const auto position = scale.position(item.axisValue);
            return position ? std::optional(*position + (item.isVertical ? plot.origin.y : plot.origin.x))
                            : std::nullopt;
        };
        const auto from = last ? place(item.isVertical ? last->y : last->x, last->plot) : std::nullopt;
        const auto to = place(item.isVertical ? plan.y : plan.x, plan.plot);
        return from && to ? *to - *from : 0;
    };
    auto items = std::move(plan.still);
    const bool scrolls = plan.plot.size != plan.viewport.size;
    if (scrolls) {
        placeScroll();
    } else {
        items.insert(
            items.end(),
            std::make_move_iterator(plan.moving.begin()),
            std::make_move_iterator(plan.moving.end())
        );
        if (state_->scroll) {
            state_->scroll->removeFromSuperview();
            state_->scroll.reset();
            state_->moving.reset();
        }
    }
    state_->still->setFrame({0, 0, size.width, size.height});
    state_->still->show(std::move(items), state_->travel);
    const std::shared_ptr<View> owner =
        scrolls ? std::static_pointer_cast<View>(state_->moving) : shared_from_this();
    const auto &legend = state_->options.legend.content;
    if (state_->legend && (state_->legend != legend || !plan.legendFrame)) {
        state_->legend->removeFromSuperview();
        state_->legend.reset();
    }
    if (legend && plan.legendFrame) {
        if (!state_->legend) {
            state_->legend = legend;
            performWithoutAnimation([&] {
                addSubview(legend);
                legend->setFrame(*plan.legendFrame);
            });
        }
        legend->setFrame(*plan.legendFrame);
    }
    for (const auto &view : state_->annotations) {
        if (std::ranges::none_of(plan.annotations, [&](const auto &shown) { return shown.view == view; })) {
            view->removeFromSuperview();
        }
    }
    state_->annotations.clear();
    for (const auto &[view, frame] : plan.annotations) {
        if (view->superview() != owner) {
            // It comes in its place, and does not fly to it.
            performWithoutAnimation([&] {
                owner->addSubview(view);
                view->setFrame(frame);
            });
        } else {
            view->setFrame(frame);
        }
        state_->annotations.push_back(view);
    }
    state_->travel = {};
}

void Chart::placeScroll() {
    const auto &plan = *state_->plan;
    if (!state_->scroll) {
        state_->scroll = std::make_shared<ScrollView>();
        state_->scroll->setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
        state_->scroll->setShowsHorizontalScrollIndicator(false);
        state_->scroll->setShowsVerticalScrollIndicator(false);
        state_->scroll->topEdgeEffect().setHidden(true);
        state_->scroll->bottomEdgeEffect().setHidden(true);
        state_->moving = detail::ChartPlot::create();
        state_->scroll->addSubview(state_->moving);
        state_->scrolling = std::make_shared<PlotScrolling>();
        state_->scrolling->didScroll = [this] {
            if (state_->isPlacing) {
                return;
            }
            state_->position = xScrollPosition();
            if (state_->positionHandler) {
                state_->positionHandler(*state_->position);
            }
        };
        state_->scrolling->aligned = [this](lightmorph::Point target) { return aligned(target); };
        state_->scroll->setDelegate(state_->scrolling);
        addSubview(state_->scroll);
    }
    state_->isPlacing = true;
    // The labels below go along with the plot, and those at its side stay.
    const auto height = bounds().size.height;
    const bool isWide = plan.plot.size.width > plan.viewport.size.width;
    const bool isTall = plan.plot.size.height > plan.viewport.size.height;
    const lightmorph::Rect frame{
        plan.viewport.origin.x,
        isTall ? plan.viewport.origin.y : -scrollMargin,
        plan.viewport.size.width,
        isTall ? plan.viewport.size.height : height + 2 * scrollMargin
    };
    state_->scroll->setFrame(frame);
    const lightmorph::Size content{plan.plot.size.width, isTall ? plan.plot.size.height : frame.size.height};
    state_->scroll->setContentSize(content);
    state_->moving->setFrame(
        {-frame.origin.x, -frame.origin.y, frame.origin.x + content.width, frame.origin.y + content.height}
    );
    state_->moving->show(plan.moving, state_->travel);
    if (isWide && state_->position) {
        const auto place = plan.x.range(*state_->position);
        const double most = content.width - frame.size.width;
        state_->scroll->setContentOffset(
            {std::clamp(place ? place->first : 0.0, 0.0, most), state_->scroll->contentOffset().y}
        );
    }
    state_->isPlacing = false;
}

lightmorph::Point Chart::aligned(lightmorph::Point target) const {
    const auto &plan = *state_->plan;
    const double most = plan.plot.size.width - plan.viewport.size.width;
    const auto value = plan.x.value(target.x);
    const auto number = detail::amount(value);
    if (target.x <= 0 || target.x >= most) {
        return target;
    }
    if (plan.x.isCategorical()) {
        if (state_->alignment) {
            const double step = plan.x.step() * *state_->alignment;
            target.x = std::min(std::round(target.x / step) * step, most);
        }
        return target;
    }
    if (!number) {
        return target;
    }
    double before = *number;
    double after = *number;
    if (state_->alignmentUnit) {
        const auto first = detail::startOf(
            detail::momentOf(*number), *state_->alignmentUnit, CalendarLocale::current().firstWeekday
        );
        before = detail::secondsOf(first);
        after = detail::secondsOf(detail::adding(first, *state_->alignmentUnit, 1));
    } else if (state_->alignment) {
        before = std::floor(*number / *state_->alignment) * *state_->alignment;
        after = before + *state_->alignment;
    }
    target.x = std::clamp(plan.x.position(*number - before < after - *number ? before : after), 0.0, most);
    return target;
}

void Chart::setXScrollPosition(const Plottable &value, bool animated) {
    state_->position = value;
    if (!state_->scroll || state_->needsPlan) {
        return;
    }
    const auto &plan = *state_->plan;
    if (const auto place = plan.x.range(value)) {
        state_->scroll->setContentOffset(
            {std::clamp(place->first, 0.0, plan.plot.size.width - plan.viewport.size.width),
             state_->scroll->contentOffset().y},
            animated
        );
    }
}

Plottable Chart::xScrollPosition() const {
    return state_->scroll ? plan().x.value(state_->scroll->bounds().origin.x)
                          : state_->position.value_or(Plottable());
}

void Chart::setScrollPositionHandler(std::function<void(const Plottable &)> handler) {
    state_->positionHandler = std::move(handler);
}

void Chart::setXScrollAlignment(std::optional<double> unit) {
    if (unit && !(*unit > 0)) {
        throw std::invalid_argument("A plot stops at multiples of a number over zero");
    }
    state_->alignment = unit;
    state_->alignmentUnit.reset();
}

void Chart::setXScrollAlignment(CalendarUnit unit) {
    state_->alignment.reset();
    state_->alignmentUnit = unit;
}

// MARK: - Selection

void Chart::setXSelectionHandler(std::function<void(const Plottable &)> handler) {
    state_->xSelection = std::move(handler);
    addGestures();
}

void Chart::setYSelectionHandler(std::function<void(const Plottable &)> handler) {
    state_->ySelection = std::move(handler);
    addGestures();
}

void Chart::setXRangeSelectionHandler(std::function<void(const Plottable &, const Plottable &)> handler) {
    state_->rangeSelection = std::move(handler);
    addGestures();
}

void Chart::setAngleSelectionHandler(std::function<void(std::optional<double>)> handler) {
    state_->angleSelection = std::move(handler);
    addGestures();
}

void Chart::addGestures() {
    if (!state_->gestures.empty()) {
        return;
    }
    const auto chart = std::static_pointer_cast<Chart>(shared_from_this());
    const auto add = [&](const std::shared_ptr<GestureRecognizer> &gesture) {
        state_->gestures.push_back(gesture);
        addGestureRecognizer(gesture);
    };
    const auto hover = std::make_shared<HoverGestureRecognizer>();
    hover->addTarget(chart, &Chart::pointerMoved);
    add(hover);
    // A finger that stays a moment chooses, and one that goes on at once scrolls what is around. It takes two
    // for a range.
    for (const unsigned fingers : {1U, 2U}) {
        const auto press = std::make_shared<LongPressGestureRecognizer>(selectionDelay);
        press->setNumberOfTouchesRequired(fingers);
        press->setAllowableMovement(std::numeric_limits<float>::max());
        // The pointer chooses while no button is down, as measured on macOS 26.
        press->setShouldReceive([](const PointerEvent &event) { return event.kind != PointerKind::Mouse; });
        press->setShouldBegin([state = state_.get(), fingers] {
            return fingers == 1 ? state->xSelection || state->ySelection || state->angleSelection
                                : state->rangeSelection != nullptr;
        });
        press->addTarget(chart, fingers == 1 ? &Chart::fingerMoved : &Chart::fingersMoved);
        add(press);
    }
    const auto drag = std::make_shared<PanGestureRecognizer>();
    drag->setShouldReceive([](const PointerEvent &event) { return event.kind == PointerKind::Mouse; });
    drag->setShouldBegin([state = state_.get()] { return state->rangeSelection != nullptr; });
    drag->addTarget(chart, &Chart::pointerDragged);
    add(drag);
}

void Chart::pointerMoved(HoverGestureRecognizer &hover) {
    select(isActive(hover) ? hover.locationInView(shared_from_this()) : std::nullopt);
}

void Chart::fingerMoved(LongPressGestureRecognizer &press) {
    select(isActive(press) ? press.locationInView(shared_from_this()) : std::nullopt);
}

void Chart::fingersMoved(LongPressGestureRecognizer &press) {
    const auto first = press.locationOfTouchInView(0, shared_from_this());
    const auto second =
        press.numberOfTouches() > 1 ? press.locationOfTouchInView(1, shared_from_this()) : first;
    selectRange(
        isActive(press) && first && second ? std::optional(std::pair(first->x, second->x)) : std::nullopt
    );
}

void Chart::pointerDragged(PanGestureRecognizer &drag) {
    const auto place = drag.locationInView(shared_from_this());
    const auto way = drag.translationInView(shared_from_this());
    selectRange(
        isActive(drag) && place && way ? std::optional(std::pair(place->x - way->x, place->x)) : std::nullopt
    );
}

void Chart::select(std::optional<lightmorph::Point> place) {
    const auto &plan = this->plan();
    const auto scrolled = state_->scroll ? state_->scroll->bounds().origin : lightmorph::Point{};
    const auto tell = [](const auto &handler, auto &last, auto value) {
        if (handler && last != value) {
            last = value;
            handler(value);
        }
    };
    const auto along = [](double place, double start, double length) {
        return std::clamp(place - start, 0.0, length);
    };
    const auto &frame = plan.viewport;
    if (place) {
        tell(
            state_->xSelection,
            state_->selectedX,
            plan.x.value(along(place->x, frame.origin.x, frame.size.width) + scrolled.x)
        );
        tell(
            state_->ySelection,
            state_->selectedY,
            plan.y.value(along(place->y, frame.origin.y, frame.size.height) + scrolled.y)
        );
        const double right = place->x - frame.origin.x - frame.size.width / 2;
        const double down = place->y - frame.origin.y - frame.size.height / 2;
        const double turn = std::atan2(right, -down) / (2 * std::numbers::pi);
        tell(
            state_->angleSelection,
            state_->selectedAngle,
            plan.slices.empty() ? std::nullopt
                                : std::optional((turn < 0 ? turn + 1 : turn) * plan.slices.back().to)
        );
    } else {
        tell(state_->xSelection, state_->selectedX, Plottable());
        tell(state_->ySelection, state_->selectedY, Plottable());
        tell(state_->angleSelection, state_->selectedAngle, std::optional<double>());
    }
}

void Chart::selectRange(std::optional<std::pair<double, double>> places) {
    const auto &plan = this->plan();
    std::pair<Plottable, Plottable> range;
    if (places) {
        const double scrolled = state_->scroll ? state_->scroll->bounds().origin.x : 0;
        const auto value = [&](double place) {
            return plan.x.value(
                std::clamp(place - plan.viewport.origin.x, 0.0, plan.viewport.size.width) + scrolled
            );
        };
        range = {
            value(std::min(places->first, places->second)), value(std::max(places->first, places->second))
        };
    }
    if (state_->rangeSelection && range != state_->selectedRange) {
        state_->selectedRange = range;
        state_->rangeSelection(range.first, range.second);
    }
}

void Chart::layoutSubviews() {
    View::layoutSubviews();
    if (state_->needsPlan || state_->size != bounds().size) {
        makePlan();
    }
}

void Chart::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    state_->needsPlan = true;
    setNeedsLayout();
}

lightmorph::Rect Chart::plotFrame() const {
    return plan().plot;
}

std::optional<double> Chart::positionForX(const Plottable &value) const {
    return plan().x.position(value);
}

std::optional<double> Chart::positionForY(const Plottable &value) const {
    return plan().y.position(value);
}

std::optional<std::pair<double, double>> Chart::rangeForX(const Plottable &value) const {
    return plan().x.range(value);
}

std::optional<std::pair<double, double>> Chart::rangeForY(const Plottable &value) const {
    return plan().y.range(value);
}

Plottable Chart::valueAtX(double position) const {
    return plan().x.value(position);
}

Plottable Chart::valueAtY(double position) const {
    return plan().y.value(position);
}

std::vector<Plottable> Chart::xDomain() const {
    return plan().x.domain();
}

std::vector<Plottable> Chart::yDomain() const {
    return plan().y.domain();
}

std::vector<AccessibilityElement> Chart::accessibilityElements() const {
    return plan().elements();
}
} // namespace morphglass
