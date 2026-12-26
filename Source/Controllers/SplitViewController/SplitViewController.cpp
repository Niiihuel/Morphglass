//
//  Created by ktiays on 2026/11/12.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "UiUi/Controllers/SplitViewController/SplitViewController.h"
#include "Source/Colors/Internal/ControlColors.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "UiUi/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "UiUi/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "UiUi/Images/Image.h"
#include "UiUi/Views/BarButtonItem/BarButtonItem.h"
#include "UiUi/Views/GradientView/GradientView.h"
#include "UiUi/Views/NavigationBar/NavigationBar.h"
#include "UiUi/Views/ScrollView/ScrollView.h"
#include "UiUi/Views/VisualEffectView/VisualEffectView.h"
#include "UiUi/VisualEffects/BlurEffect.h"
#include <algorithm>
#include <stdexcept>

namespace uiui {
namespace {
constexpr double secondaryMinimumWidth = 448;
// What a column that covers the secondary one leaves of it.
constexpr double uncoveredWidth = 44;
constexpr double handleWidth = 13;
constexpr double shadeWidth = 8;
// A finger that brings a column begins this close to the edge. The hosts do not tell a screen's edges.
constexpr double edgeRegionWidth = 24;
constexpr double backgroundBlurRadius = 15;

// Measured in the pictures of Apple's guidelines: a sidebar over a picture and over nothing, in light and
// dark mode, and the one of a Mac's window, which is grayer.
Color sidebarTint() {
    static const Color color = Color::dynamic([](const TraitCollection &traits) {
        const bool mac = traits.userInterfaceIdiom == UserInterfaceIdiom::Mac;
        if (traits.userInterfaceStyle == UserInterfaceStyle::Dark) {
            const float value = mac ? 51 / 255.f : 35 / 255.f;
            return Color(value, value, value, 0.72f);
        }
        const float value = mac ? 212 / 255.f : 1;
        return Color(value, value, value, 0.68f);
    });
    return color;
}

// A Mac's sidebar has no edge but where its color ends.
Color edgeColor(UserInterfaceStyle style, float white, float alpha) {
    return Color::dynamic([=](const TraitCollection &traits) {
        const bool shows =
            traits.userInterfaceIdiom != UserInterfaceIdiom::Mac &&
            (traits.userInterfaceStyle == UserInterfaceStyle::Dark) == (style == UserInterfaceStyle::Dark);
        return shows ? Color(white, white, white, alpha) : Color(white, white, white, 0);
    });
}
} // namespace

// Where a column ends. A sidebar, which has a material of its own, has a line in dark mode and a shade over
// the next column in light mode, and nothing on the Mac; the others have a separator. It takes the drags at
// both sides of it.
class SplitViewController::Edge final : public View {
    public:
    void install() {
        shade_ = GradientView::create(
            Gradient::linear(
                Gradient::evenly(
                    {edgeColor(UserInterfaceStyle::Light, 0, 0.04f),
                     edgeColor(UserInterfaceStyle::Light, 0, 0)}
                ),
                {0, 0.5},
                {1, 0.5}
            )
        );
        line_ = std::make_shared<View>();
        for (const std::shared_ptr<View> &view : {std::static_pointer_cast<View>(shade_), line_}) {
            view->setUserInteractionEnabled(false);
            addSubview(view);
        }
    }

    void setSidebar(bool sidebar) {
        shade_->setHidden(!sidebar);
        line_->setBackgroundColor(
            sidebar ? edgeColor(UserInterfaceStyle::Dark, 1, 0.16f) : Color::separator()
        );
    }

    // Its center is where the column ends.
    void place(double end, double height, bool reversed) {
        setFrame({end - handleWidth / 2, 0, handleWidth, height});
        const double line = 1 / std::max(1.0, traitCollection().displayScale);
        const double middle = handleWidth / 2;
        line_->setFrame({reversed ? middle : middle - line, 0, line, height});
        shade_->setTransform({});
        shade_->setFrame({reversed ? middle - shadeWidth : middle, 0, shadeWidth, height});
        if (reversed) {
            shade_->setTransform(ipr::Transform3D::scale(-1, 1));
        }
    }

    // When the drag began.
    double startWidth = 0;

    private:
    std::shared_ptr<GradientView> shade_;
    std::shared_ptr<View> line_;
};

class SplitViewController::Interaction final : public GestureRecognizerDelegate {
    public:
    explicit Interaction(SplitViewController &owner) : owner_(owner) {}

    bool gestureRecognizerShouldBegin(const GestureRecognizer &recognizer) override {
        return &recognizer != owner_.edgePan_.get() || owner_.canPresentWithGesture();
    }

    bool shouldReceiveTouch(const GestureRecognizer &recognizer, const Touch &touch) override {
        if (&recognizer != owner_.edgePan_.get()) {
            return true;
        }
        const auto &view = owner_.view_;
        const bool reverse =
            view->effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
        const auto point = touch.locationInView(view);
        return touch.type() == PointerKind::Touch && point &&
               (reverse ? view->bounds().size.width - point->x : point->x) < edgeRegionWidth;
    }

    bool
    shouldBeRequiredToFailBy(const GestureRecognizer &recognizer, const GestureRecognizer &other) override {
        return &recognizer == owner_.edgePan_.get() && other.isGestureType(GestureType::Pan) &&
               std::dynamic_pointer_cast<ScrollView>(other.view()) != nullptr;
    }

    void uncover() {
        owner_.setShownCount(0, true);
    }

    void present(PanGestureRecognizer &pan) {
        owner_.handlePresentation(pan);
    }

    void resize(PanGestureRecognizer &pan) {
        owner_.handleResizing(pan);
    }

    private:
    SplitViewController &owner_;
};

SplitViewController::SplitViewController() {
    slot(Column::Secondary).width.minimum = secondaryMinimumWidth;
}

SplitViewController::~SplitViewController() = default;

void SplitViewController::setViewController(
    const std::shared_ptr<ViewController> &controller, Column column
) {
    if (isViewLoaded()) {
        throw std::logic_error("A split view controller's columns are set before its view loads");
    }
    if (!controller) {
        throw std::invalid_argument("A split view column needs a controller");
    }
    auto &[stored, navigation, width, dragged, edge, button, pushed] = slot(column);
    if (stored == controller) {
        return;
    }
    if (navigation) {
        navigation->willMoveToParent(nullptr);
        navigation->removeFromParent();
    }
    auto wrapped = std::dynamic_pointer_cast<NavigationController>(controller);
    if (!wrapped) {
        wrapped = std::make_shared<NavigationController>();
        wrapped->setViewControllers({controller});
    }
    addChild(wrapped);
    wrapped->didMoveToParent(std::static_pointer_cast<ViewController>(shared_from_this()));
    stored = controller;
    navigation = wrapped;
}

std::shared_ptr<ViewController> SplitViewController::viewController(Column column) const {
    return slot(column).controller;
}

std::shared_ptr<NavigationController> SplitViewController::navigationController(Column column) const {
    return slot(column).navigation;
}

// MARK: Columns

std::vector<SplitViewController::Column> SplitViewController::sidebars() const {
    if (slot(Column::Supplementary).navigation) {
        return {Column::Primary, Column::Supplementary};
    }
    return {Column::Primary};
}

SplitViewController::SplitBehavior SplitViewController::splitBehavior() const {
    if (preferredBehavior_ != SplitBehavior::Automatic) {
        return preferredBehavior_;
    }
    const double width = isViewLoaded() ? view_->bounds().size.width : 0;
    double needed = slot(Column::Secondary).width.minimum;
    const auto columns = sidebars();
    for (const auto column : columns) {
        needed += slot(column).width.minimum;
    }
    if (width <= 0 || width >= needed) {
        return SplitBehavior::Tile;
    }
    const bool fitsOne = width >= needed - slot(Column::Primary).width.minimum;
    return columns.size() > 1 && fitsOne ? SplitBehavior::Displace : SplitBehavior::Overlay;
}

size_t SplitViewController::shownCount() const {
    const size_t most = sidebars().size();
    if (shown_) {
        return std::min(*shown_, most);
    }
    switch (preferredDisplayMode_) {
        case DisplayMode::SecondaryOnly:
            return 0;
        case DisplayMode::OneBesideSecondary:
        case DisplayMode::OneOverSecondary:
            return 1;
        case DisplayMode::TwoBesideSecondary:
        case DisplayMode::TwoOverSecondary:
        case DisplayMode::TwoDisplaceSecondary:
            return most;
        case DisplayMode::Automatic:
            break;
    }
    switch (splitBehavior()) {
        case SplitBehavior::Overlay:
            return 0;
        case SplitBehavior::Displace:
            return 1;
        default:
            return most;
    }
}

SplitViewController::DisplayMode SplitViewController::displayModeFor(size_t count) const {
    if (count == 0) {
        return DisplayMode::SecondaryOnly;
    }
    const auto behavior = splitBehavior();
    if (behavior == SplitBehavior::Overlay) {
        return count == 1 ? DisplayMode::OneOverSecondary : DisplayMode::TwoOverSecondary;
    }
    if (count == 1) {
        return DisplayMode::OneBesideSecondary;
    }
    return behavior == SplitBehavior::Displace ? DisplayMode::TwoDisplaceSecondary
                                               : DisplayMode::TwoBesideSecondary;
}

SplitViewController::DisplayMode SplitViewController::displayMode() const {
    return displayModeFor(shownCount());
}

void SplitViewController::setPreferredDisplayMode(DisplayMode mode, bool animated) {
    const auto shown = shownCount();
    preferredDisplayMode_ = mode;
    shown_.reset();
    const auto wanted = shownCount();
    shown_ = shown;
    setShownCount(wanted, animated);
    shown_.reset();
}

void SplitViewController::setPreferredSplitBehavior(SplitBehavior behavior) {
    preferredBehavior_ = behavior;
    if (isViewLoaded()) {
        view_->setNeedsLayout();
    }
}

bool SplitViewController::isShowing(Column column) const {
    if (collapsed_) {
        const auto controllers = pushedControllers(column);
        const auto top = slot(Column::Primary).navigation->topViewController();
        return !controllers.empty() && controllers.back() == top;
    }
    const auto columns = sidebars();
    const auto found = std::ranges::find(columns, column);
    return column == Column::Secondary ||
           (found != columns.end() && static_cast<size_t>(columns.end() - found) <= shownCount());
}

void SplitViewController::showColumn(Column column, bool animated) {
    if (column == Column::Supplementary && sidebars().size() < 2) {
        throw std::invalid_argument("The split view has no supplementary column");
    }
    if (collapsed_) {
        std::vector<std::shared_ptr<ViewController>> stack;
        for (const auto each : {Column::Primary, Column::Supplementary, Column::Secondary}) {
            auto &slot = this->slot(each);
            if (each > column || !slot.navigation) {
                continue;
            }
            auto controllers = pushedControllers(each);
            if (controllers.empty() && each != Column::Primary) {
                // They were popped, or the delegate kept them out.
                controllers =
                    slot.pushed.empty() ? slot.navigation->viewControllers() : std::move(slot.pushed);
                slot.navigation->setViewControllers({}, false);
                slot.pushed = controllers;
            }
            stack.insert(stack.end(), controllers.begin(), controllers.end());
        }
        slot(Column::Primary).navigation->setViewControllers(stack, animated);
        return;
    }
    if (column == Column::Secondary) {
        if (splitBehavior() == SplitBehavior::Overlay) {
            setShownCount(0, animated);
        } else if (splitBehavior() == SplitBehavior::Displace) {
            setShownCount(std::min<size_t>(shownCount(), 1), animated);
        }
        return;
    }
    const auto columns = sidebars();
    const auto position = static_cast<size_t>(columns.end() - std::ranges::find(columns, column));
    setShownCount(std::max(shownCount(), position), animated);
}

void SplitViewController::hideColumn(Column column, bool animated) {
    if (collapsed_) {
        if (column != Column::Primary && isShowing(column)) {
            const bool toSupplementary = column == Column::Secondary && sidebars().size() > 1;
            showColumn(toSupplementary ? Column::Supplementary : Column::Primary, animated);
        }
        return;
    }
    if (column == Column::Secondary) {
        return;
    }
    const auto columns = sidebars();
    const auto position = static_cast<size_t>(columns.end() - std::ranges::find(columns, column));
    if (position > 0) {
        setShownCount(std::min(shownCount(), position - 1), animated);
    }
}

void SplitViewController::setPresentsWithGesture(bool presents) {
    presentsWithGesture_ = presents;
    updateButtons(false);
}

void SplitViewController::setDisplayModeButtonVisibility(ButtonVisibility visibility) {
    buttonVisibility_ = visibility;
    updateButtons(false);
}

const SplitViewController::ColumnWidth &SplitViewController::columnWidth(Column column) const {
    return slot(column).width;
}

void SplitViewController::setColumnWidth(ColumnWidth width, Column column) {
    if (width.minimum < 0 || width.maximum < width.minimum) {
        throw std::invalid_argument("A column's maximum width cannot be below its minimum");
    }
    slot(column).width = width;
    slot(column).draggedWidth.reset();
    if (isViewLoaded()) {
        view_->setNeedsLayout();
    }
}

void SplitViewController::setPrimaryBackgroundStyle(BackgroundStyle style) {
    backgroundStyle_ = style;
    if (background_) {
        background_->setHidden(collapsed_ || style == BackgroundStyle::None);
        slot(Column::Primary).edge->setSidebar(style == BackgroundStyle::Sidebar);
    }
}

// A column takes its preferred width and shrinks toward its minimum only when the secondary column would be
// narrower than its minimum.
double SplitViewController::widthOf(Column column) const {
    if (!isViewLoaded() || !slot(column).navigation) {
        return 0;
    }
    const double room = detail::ViewAnimationState::finalBounds(*view_).size.width;
    if (column == Column::Secondary) {
        return room;
    }
    const auto &[controller, navigation, width, dragged, edge, button, pushed] = slot(column);
    double most = room - uncoveredWidth;
    if (splitBehavior() != SplitBehavior::Overlay) {
        most = room - slot(Column::Secondary).width.minimum;
        // The primary gives way before the supplementary.
        if (splitBehavior() == SplitBehavior::Tile && column == Column::Primary && sidebars().size() > 1) {
            most -= widthOf(Column::Supplementary);
        } else if (splitBehavior() == SplitBehavior::Tile && column == Column::Supplementary) {
            most -= slot(Column::Primary).width.minimum;
        }
    }
    const double preferred =
        dragged.value_or(width.preferredFraction ? room * *width.preferredFraction : width.preferred);
    return std::max(width.minimum, std::min(std::clamp(preferred, width.minimum, width.maximum), most));
}

void SplitViewController::setShownCount(size_t count, bool animated) {
    const size_t previous = shownCount();
    const auto columns = sidebars();
    count = std::min(count, columns.size());
    if (count == previous) {
        return;
    }
    if (const auto delegate = delegate_.lock()) {
        delegate->willChangeToDisplayMode(*this, displayModeFor(count));
        for (size_t index = 0; index < columns.size(); ++index) {
            const size_t position = columns.size() - index;
            if (position > previous && position <= count) {
                delegate->willShowColumn(*this, columns[index]);
            } else if (position <= previous && position > count) {
                delegate->willHideColumn(*this, columns[index]);
            }
        }
    }
    shown_ = count;
    if (isViewLoaded() && !collapsed_) {
        updateColumns(previous, animated);
    }
}

void SplitViewController::updateColumns(size_t previous, bool animated) {
    const auto columns = sidebars();
    const size_t count = shownCount();
    // The ones that come start out of the way.
    for (size_t index = 0; index < columns.size(); ++index) {
        if (columns.size() - index <= count) {
            setColumnVisible(columns[index], true);
        }
    }
    if (animated && view_->window()) {
        View::performWithoutAnimation([&] {
            shown_ = previous;
            layoutColumns();
            shown_ = count;
        });
        animateColumns(0.5);
    } else {
        changingColumns_ = false;
        updateButtons(false);
        view_->setNeedsLayout();
    }
}

void SplitViewController::animateColumns(double duration) {
    changingColumns_ = true;
    updateButtons(true);
    const auto weak = std::weak_ptr(std::static_pointer_cast<SplitViewController>(shared_from_this()));
    const auto change = [this] {
        layoutColumns();
        view_->layoutIfNeeded();
    };
    const auto finish = [weak, change = ++change_](bool) {
        // The columns that left are taken out, unless another change goes on.
        if (const auto self = weak.lock(); self && self->change_ == change) {
            self->changingColumns_ = false;
            self->view_->setNeedsLayout();
        }
    };
    if (traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Mac) {
        // As a split view of AppKit.
        View::animate(0.25, 0, AnimationOptions(), change, finish);
    } else {
        View::animateSpring(duration, 0, 0, 0, AnimationOptions(), change, finish);
    }
}

void SplitViewController::layoutColumns() {
    // Not `bounds`, which are the ones presented while they animate.
    const auto bounds = detail::ViewAnimationState::finalBounds(*view_);
    const bool reverse =
        view_->effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const auto columns = sidebars();
    const size_t count = shownCount();
    const auto behavior = splitBehavior();
    const auto place = [&](double x, double width) {
        return ipr::Rect{
            bounds.origin.x + (reverse ? bounds.size.width - x - width : x),
            bounds.origin.y,
            width,
            bounds.size.height
        };
    };
    const auto safe = view_->safeAreaInsets();
    double end = -departed_;
    double firstWidth = 0;
    for (size_t index = 0; index < columns.size(); ++index) {
        const bool shows = columns.size() - index <= count;
        const double width = widthOf(columns[index]);
        const double x = shows ? end : std::min(end, 0.0) - width;
        if (shows) {
            firstWidth = firstWidth > 0 ? firstWidth : width;
            end += width;
        }
        const auto &[controller, navigation, limits, dragged, edge, button, pushed] = slot(columns[index]);
        const auto frame = place(x, width);
        navigation->view()->setFrame(frame);
        // Those of its place at the edge: a column slides in and out whole, however much of it is outside.
        const bool first = columns.size() - index >= count;
        navigation->setContentOverlayInsets(
            {safe.top, first && !reverse ? safe.left : 0, safe.bottom, first && reverse ? safe.right : 0}
        );
        edge->place(reverse ? frame.origin.x : frame.origin.x + width, bounds.size.height, reverse);
        // Out of the way it ends where a finger that brings the column begins.
        edge->setUserInteractionEnabled(shows);
        if (columns[index] == Column::Primary) {
            background_->setFrame(frame);
            background_->contentView()->setFrame({0, 0, width, bounds.size.height});
        }
    }
    // The secondary spans the window beneath the others, with its safe area starting at their edge.
    const auto &secondary = slot(Column::Secondary).navigation;
    double covered = 0;
    double shift = 0;
    if (behavior == SplitBehavior::Displace && count > 1) {
        shift = firstWidth - departed_;
        covered = end - shift;
    } else if (behavior != SplitBehavior::Overlay) {
        covered = std::max(0.0, end);
    }
    secondary->view()->setFrame(place(shift, bounds.size.width));
    secondary->setContentOverlayInsets(
        {safe.top,
         reverse ? safe.left : std::max(safe.left, covered),
         safe.bottom,
         reverse ? std::max(safe.right, covered) : safe.right}
    );
    const bool covers = behavior == SplitBehavior::Overlay && count > 0;
    dimming_->setFrame(bounds);
    dimming_->setUserInteractionEnabled(covers);
    dimming_->setAlpha(covers ? (firstWidth > 0 && count == 1 ? 1 - departed_ / firstWidth : 1) : 0);
}

// MARK: The button

void SplitViewController::updateButtons(bool animated) {
    if (!isViewLoaded()) {
        return;
    }
    const auto columns = sidebars();
    const size_t count = shownCount();
    const bool visible =
        !collapsed_ && (buttonVisibility_ == ButtonVisibility::Always ||
                        (buttonVisibility_ == ButtonVisibility::Automatic && presentsWithGesture_));
    // The first column that shows has it: at its end in the sidebar, which it hides, and before the back
    // button in the others, which it shows what is before.
    const auto first = count == 0 ? Column::Secondary : columns[columns.size() - count];
    for (const auto column : {Column::Primary, Column::Supplementary, Column::Secondary}) {
        auto &slot = this->slot(column);
        if (!slot.navigation) {
            continue;
        }
        if (!visible || column != first) {
            slot.navigation->navigationBar()->setContainerItem(nullptr, false, animated);
            continue;
        }
        if (!slot.button) {
            slot.button = std::make_shared<BarButtonItem>(
                "Sidebar",
                [weak = std::weak_ptr(std::static_pointer_cast<SplitViewController>(shared_from_this()))] {
                    if (const auto self = weak.lock()) {
                        self->performButton();
                    }
                }
            );
            slot.button->setIdentifier("SplitViewDisplayMode");
        }
        const bool tiles = splitBehavior() == SplitBehavior::Tile || column == Column::Primary;
        const bool reverse =
            view_->effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
        slot.button->setImage(
            Image::systemNamed(
                tiles     ? "sidebar.left"
                : reverse ? "chevron.forward"
                          : "chevron.backward",
                ImageSymbolConfiguration::withPointSize(
                    17, ImageSymbolWeight::Medium, ImageSymbolScale::Large
                )
            )
        );
        slot.navigation->navigationBar()->setContainerItem(slot.button, column == Column::Primary, animated);
    }
}

void SplitViewController::performButton() {
    const size_t most = sidebars().size();
    const size_t count = shownCount();
    setShownCount(count == most ? most - 1 : count + 1, true);
}

// MARK: Gestures

bool SplitViewController::canPresentWithGesture() const {
    if (!presentsWithGesture_ || collapsed_ || changingColumns_ || shownCount() >= sidebars().size()) {
        return false;
    }
    // Going back comes first.
    const auto columns = sidebars();
    const auto first = shownCount() == 0 ? Column::Secondary : columns[columns.size() - shownCount()];
    return slot(first).navigation->viewControllers().size() < 2;
}

void SplitViewController::handlePresentation(PanGestureRecognizer &pan) {
    const bool reverse =
        view_->effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const double way = (reverse ? -1 : 1) * pan.translationInView(view_).value_or(ipr::Point{}).x;
    const double speed = (reverse ? -1 : 1) * pan.velocityInView(view_).value_or(ipr::Point{}).x;
    const bool brings = &pan == edgePan_.get();
    if (pan.state() == GestureState::Began && brings) {
        setShownCount(shownCount() + 1, false);
    }
    const size_t count = shownCount();
    if (count == 0) {
        return;
    }
    const auto columns = sidebars();
    const double width = widthOf(columns[columns.size() - count]);
    const double departed = std::clamp((brings ? width : 0) - way, 0.0, width);
    if (pan.state() == GestureState::Began || pan.state() == GestureState::Changed) {
        departed_ = departed;
        layoutColumns();
        return;
    }
    // Where it would come to rest.
    const bool stays = pan.state() == GestureState::Ended ? departed - 0.15 * speed < width / 2 : !brings;
    View::performWithoutAnimation([&] {
        departed_ = departed;
        layoutColumns();
    });
    departed_ = 0;
    if (!stays) {
        // It leaves from where it is, not from its place.
        if (const auto delegate = delegate_.lock()) {
            delegate->willChangeToDisplayMode(*this, displayModeFor(count - 1));
            delegate->willHideColumn(*this, columns[columns.size() - count]);
        }
        shown_ = count - 1;
    }
    animateColumns(0.4);
}

void SplitViewController::handleResizing(PanGestureRecognizer &pan) {
    for (const auto column : sidebars()) {
        auto &slot = this->slot(column);
        if (slot.edge != pan.view()) {
            continue;
        }
        if (pan.state() == GestureState::Began) {
            slot.draggedWidth = widthOf(column);
            slot.edge->startWidth = *slot.draggedWidth;
        }
        if (pan.state() != GestureState::Began && pan.state() != GestureState::Changed) {
            return;
        }
        const bool reverse =
            view_->effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
        const double way = pan.translationInView(view_).value_or(ipr::Point{}).x;
        const double wanted = slot.edge->startWidth + (reverse ? -way : way);
        slot.draggedWidth = std::clamp(wanted, slot.width.minimum, slot.width.maximum);
        if (wanted < slot.width.minimum / 2) {
            // It ends the drag.
            pan.setEnabled(false);
            pan.setEnabled(true);
            hideColumn(column);
            return;
        }
        view_->setNeedsLayout();
        return;
    }
}

void SplitViewController::showDetailViewController(const std::shared_ptr<ViewController> &controller) {
    if (!controller || std::dynamic_pointer_cast<NavigationController>(controller)) {
        throw std::invalid_argument(
            "A split view's detail is a controller that is not a navigation controller"
        );
    }
    auto &secondary = slot(Column::Secondary);
    if (!secondary.navigation) {
        setViewController(controller, Column::Secondary);
        return;
    }
    if (!collapsed_) {
        secondary.navigation->setViewControllers({controller}, false);
        return;
    }
    const auto &primary = slot(Column::Primary).navigation;
    auto stack = primary->viewControllers();
    if (!secondary.pushed.empty()) {
        const auto first = std::find(stack.begin(), stack.end(), secondary.pushed.front());
        stack.erase(first, stack.end());
    }
    stack.push_back(controller);
    secondary.pushed = {controller};
    primary->setViewControllers(stack, true);
}

std::shared_ptr<ViewController> SplitViewController::childForHomeIndicatorAutoHidden() const {
    const auto &primary = slot(Column::Primary).navigation;
    const auto &secondary = slot(Column::Secondary).navigation;
    return collapsed_ || !secondary ? primary : secondary;
}

void SplitViewController::loadView() {
    auto view = std::make_shared<View>();
    view->setBackgroundColor(detail::surfaceColor());
    setView(view);
}

void SplitViewController::viewDidLoad() {
    ViewController::viewDidLoad();
    if (!slot(Column::Primary).navigation) {
        throw std::logic_error("A split view controller needs a primary column");
    }
    // A secondary column without a controller is an empty navigation controller.
    auto &secondary = slot(Column::Secondary).navigation;
    if (!secondary) {
        secondary = std::make_shared<NavigationController>();
        addChild(secondary);
        secondary->didMoveToParent(std::static_pointer_cast<ViewController>(shared_from_this()));
    }
    interaction_ = std::make_shared<Interaction>(*this);
    dimming_ = std::make_shared<View>();
    dimming_->setBackgroundColor(Color::dynamic([](const TraitCollection &traits) {
        return Color(0, 0, 0, traits.userInterfaceStyle == UserInterfaceStyle::Dark ? 0.48f : 0.2f);
    }));
    dimming_->setAlpha(0);
    dimming_->setUserInteractionEnabled(false);
    auto tap = std::make_shared<TapGestureRecognizer>();
    tap->addTarget(interaction_, &Interaction::uncover);
    dimming_->addGestureRecognizer(tap);
    auto swipe = std::make_shared<PanGestureRecognizer>();
    swipe->addTarget(interaction_, &Interaction::present);
    dimming_->addGestureRecognizer(swipe);
    background_ = std::make_shared<VisualEffectView>(BlurEffect::effectWithBlurRadius(backgroundBlurRadius));
    background_->setUserInteractionEnabled(false);
    background_->setHidden(backgroundStyle_ == BackgroundStyle::None);
    background_->contentView()->setBackgroundColor(sidebarTint());
    edgePan_ = std::make_shared<PanGestureRecognizer>();
    edgePan_->setMaximumNumberOfTouches(1);
    edgePan_->setDelegate(interaction_);
    edgePan_->addTarget(interaction_, &Interaction::present);
    view_->addGestureRecognizer(edgePan_);
    view_->addSubview(dimming_);
    view_->addSubview(background_);
    for (const auto column : sidebars()) {
        auto &edge = slot(column).edge;
        edge = std::make_shared<Edge>();
        edge->install();
        edge->setSidebar(column == Column::Primary && backgroundStyle_ == BackgroundStyle::Sidebar);
        auto pan = std::make_shared<PanGestureRecognizer>();
        pan->setHysteresis(2);
        pan->addTarget(interaction_, &Interaction::resize);
        edge->addGestureRecognizer(pan);
        view_->addSubview(edge);
    }
    setColumnVisible(Column::Secondary, true);
    setColumnVisible(Column::Primary, true);
    updateColumnTraits();
    updateLayoutEnvironment();
}

void SplitViewController::traitCollectionDidChange(const TraitCollection &previous) {
    ViewController::traitCollectionDidChange(previous);
    // The split view collapses or expands as its size class changes, before its subtree receives the new
    // traits and before it appears in a window that gives it them; while a column's navigation controller
    // is changing its stack, the next layout does. A view that is still loading does it when it has loaded.
    if (dimming_ && previous.horizontalSizeClass != traitCollection().horizontalSizeClass) {
        updateLayoutEnvironment();
        view_->setNeedsLayout();
    }
}

// The first layout takes out the columns that do not fit, which would have appeared by then.
std::vector<std::shared_ptr<ViewController>> SplitViewController::childrenForAppearanceForwarding() const {
    auto children = ViewController::childrenForAppearanceForwarding();
    if (!collapsed_) {
        const auto columns = sidebars();
        for (size_t index = 0; index + shownCount() < columns.size(); ++index) {
            const auto &navigation = slot(columns[index]).navigation;
            // One that is still leaving has to know.
            if (navigation->appearanceState() != AppearanceState::Appeared) {
                std::erase(children, navigation);
            }
        }
    }
    return children;
}

void SplitViewController::viewWillLayoutSubviews() {
    ViewController::viewWillLayoutSubviews();
    updateLayoutEnvironment();
    if (collapsed_) {
        slot(Column::Primary).navigation->view()->setFrame(view_->bounds());
        return;
    }
    // With another width the columns that fit are others, and the user's choice was for the ones before.
    const auto behavior = splitBehavior();
    if (behavior_ != behavior) {
        if (behavior_) {
            shown_.reset();
        }
        behavior_ = behavior;
        updateButtons(false);
    }
    if (!changingColumns_) {
        const auto columns = sidebars();
        for (size_t index = 0; index < columns.size(); ++index) {
            setColumnVisible(columns[index], columns.size() - index <= shownCount());
        }
    }
    layoutColumns();
}

DirectionalEdgeInsets
SplitViewController::systemMinimumLayoutMarginsForChild(const ViewController &child) const {
    if (!collapsed_ && isViewLoaded()) {
        for (const auto column : sidebars()) {
            if (&child == slot(column).navigation.get()) {
                const auto safe = view_->safeAreaInsets();
                return horizontalContentMarginForViewWidth(widthOf(column), {0, safe.left, 0, 0});
            }
        }
    }
    return ViewController::systemMinimumLayoutMarginsForChild(child);
}

// Expanded, the first columns are horizontally compact, the primary with the split view context 1, and the
// secondary keeps the inherited size class with context 4; collapsed, all have context 0 and no size class
// override.
void SplitViewController::updateColumnTraits() {
    // The sidebar's margins follow the column (systemMinimumLayoutMarginsForChild); its controllers' root
    // views take them through their parents.
    const auto invalidate = [](const auto &self, ViewController &controller) -> void {
        controller.setEnvironmentNeedsUpdate();
        for (const auto &child : controller.children()) {
            self(self, *child);
        }
    };
    const auto update = [&](Column column, SplitViewControllerContext context) {
        const auto &navigation = slot(column).navigation;
        if (!navigation) {
            return;
        }
        TraitCollection traits;
        traits.splitViewControllerContext = collapsed_ ? SplitViewControllerContext::None : context;
        if (!collapsed_ && column != Column::Secondary) {
            traits.horizontalSizeClass = UserInterfaceSizeClass::Compact;
        }
        setOverrideTraitCollection(traits, navigation);
        if (column != Column::Secondary) {
            invalidate(invalidate, *navigation);
        }
    };
    update(Column::Primary, SplitViewControllerContext::Primary);
    update(Column::Supplementary, SplitViewControllerContext::Supplementary);
    update(Column::Secondary, SplitViewControllerContext::Secondary);
}

void SplitViewController::updateLayoutEnvironment() {
    const bool compact = traitCollection().horizontalSizeClass == UserInterfaceSizeClass::Compact;
    if (compact == collapsed_ || std::ranges::any_of(slots_, [](const Slot &slot) {
            return slot.navigation && slot.navigation->isTransitioning();
        })) {
        return;
    }
    changingColumns_ = false;
    departed_ = 0;
    if (compact) {
        collapseColumns();
    } else {
        expandColumns();
    }
    for (const auto column : sidebars()) {
        slot(column).edge->setHidden(collapsed_);
    }
    background_->setHidden(collapsed_ || backgroundStyle_ == BackgroundStyle::None);
    dimming_->setHidden(collapsed_);
    updateButtons(false);
    setNeedsUpdateOfHomeIndicatorAutoHidden();
    if (const auto delegate = delegate_.lock()) {
        const auto keep = shared_from_this();
        if (collapsed_) {
            delegate->didCollapse(*this);
        } else {
            delegate->didExpand(*this);
        }
    }
}

// On collapse, the other navigation controllers' view controllers are moved onto the primary stack
// instead of nesting navigation controllers, showing the same controllers without animation.
void SplitViewController::collapseColumns() {
    auto top = Column::Secondary;
    if (const auto delegate = delegate_.lock()) {
        top = delegate->topColumnForCollapsingToProposedTopColumn(*this, top);
    }
    setColumnVisible(Column::Secondary, false);
    setColumnVisible(Column::Supplementary, false);
    setColumnVisible(Column::Primary, true);
    // The columns take their collapsed traits and margins before the stacks change, which lays them out.
    collapsed_ = true;
    updateColumnTraits();
    const auto &primary = slot(Column::Primary).navigation;
    primary->clearContentOverlayInsets();
    auto stack = primary->viewControllers();
    const size_t own = stack.size();
    for (const auto column : {Column::Supplementary, Column::Secondary}) {
        auto &slot = this->slot(column);
        slot.pushed.clear();
        // Skip a navigation controller without a root controller.
        if (column > top || !slot.navigation || slot.navigation->viewControllers().empty()) {
            continue;
        }
        slot.pushed = slot.navigation->viewControllers();
        slot.navigation->setViewControllers({}, false);
        stack.insert(stack.end(), slot.pushed.begin(), slot.pushed.end());
    }
    if (stack.size() > own) {
        primary->setViewControllers(stack, false);
    }
}

std::vector<std::shared_ptr<ViewController>> SplitViewController::pushedControllers(Column column) const {
    const auto &stack = slot(Column::Primary).navigation->viewControllers();
    const auto startOf = [&](Column other) {
        const auto &pushed = slot(other).pushed;
        return pushed.empty() ? stack.end() : std::find(stack.begin(), stack.end(), pushed.front());
    };
    const auto secondary = startOf(Column::Secondary);
    const auto supplementary = std::min(startOf(Column::Supplementary), secondary);
    switch (column) {
        case Column::Primary:
            return {stack.begin(), supplementary};
        case Column::Supplementary:
            return {supplementary, secondary};
        case Column::Secondary:
            return {secondary, stack.end()};
    }
    return {};
}

// On expand, each column shows its own navigation controller again, returning the controllers
// still on the primary stack along with any controllers pushed above them (or restoring the saved stack
// if they were popped).
void SplitViewController::expandColumns() {
    collapsed_ = false;
    updateColumnTraits();
    const auto &primary = slot(Column::Primary).navigation;
    const auto own = pushedControllers(Column::Primary);
    std::array<std::vector<std::shared_ptr<ViewController>>, 3> stacks;
    for (const auto column : {Column::Supplementary, Column::Secondary}) {
        const auto controllers = pushedControllers(column);
        const auto &pushed = slot(column).pushed;
        stacks[static_cast<size_t>(column)] = controllers.empty() ? pushed : controllers;
    }
    if (own.size() != primary->viewControllers().size()) {
        primary->setViewControllers(own, false);
    }
    for (const auto column : {Column::Supplementary, Column::Secondary}) {
        auto &stack = stacks[static_cast<size_t>(column)];
        slot(column).pushed.clear();
        if (!stack.empty()) {
            slot(column).navigation->setViewControllers(std::move(stack), false);
        }
    }
    setColumnVisible(Column::Secondary, true);
}

void SplitViewController::setColumnVisible(Column column, bool visible) {
    const auto &navigation = slot(column).navigation;
    if (!navigation) {
        return;
    }
    const auto view = navigation->view();
    if ((view->superview() == view_) == visible) {
        return;
    }
    const bool appeared = appearanceState() == AppearanceState::Appeared;
    if (appeared) {
        navigation->beginAppearanceTransition(visible, false);
    }
    if (visible) {
        // Above the secondary go the dimming, the supplementary, the sidebar's background and the sidebar.
        const auto &subviews = view_->subviews();
        size_t index = 0;
        if (column != Column::Secondary) {
            const auto beneath =
                column == Column::Primary ? std::static_pointer_cast<View>(background_) : dimming_;
            index = static_cast<size_t>(std::ranges::find(subviews, beneath) - subviews.begin()) + 1;
        }
        view_->insertSubview(view, index);
    } else {
        view->removeFromSuperview();
    }
    if (appeared) {
        navigation->endAppearanceTransition();
    }
}
} // namespace uiui
