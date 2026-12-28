//
//  Created by ktiays on 2026/11/12.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include <array>

namespace morphglass {
class PanGestureRecognizer;
class VisualEffectView;

// Two or three columns, each with less of a hierarchy than the one before it: a sidebar, a list of what it
// has chosen, and the content. There are three once the supplementary column has a controller.
//
// Each column is a navigation controller: a controller that is not one is wrapped in one the split view
// creates. In a horizontally compact environment the split view collapses into the primary column's
// navigation controller, with the controllers of the other columns pushed on top of its own, and it expands
// again when the width becomes regular.
//
// The content spans the whole width, and what of it is beneath the sidebar shows through its material: a
// BackgroundExtensionView fills that room with the picture beside it. A NavigationSplitView's column
// visibility is the preferred display mode, and its balanced and prominent detail styles are the behaviors
// that tile and overlay. For a column at the other side, see InspectorController.
class SplitViewController : public ViewController {
    public:
    enum class Column { Primary, Supplementary, Secondary };

    // Which columns show, and where the secondary one is.
    enum class DisplayMode {
        Automatic,
        SecondaryOnly,
        OneBesideSecondary,
        OneOverSecondary,
        TwoBesideSecondary,
        TwoOverSecondary,
        TwoDisplaceSecondary
    };

    // What the other columns do to the secondary one: they leave it the rest of the width, they cover it, or
    // the last one to come moves it out at the other side.
    enum class SplitBehavior { Automatic, Tile, Overlay, Displace };

    enum class ButtonVisibility { Automatic, Never, Always };

    enum class BackgroundStyle { None, Sidebar };

    struct ColumnWidth {
        double minimum = 280;
        double preferred = 320;
        double maximum = 400;
        // Of the split view's width, in place of the preferred width.
        std::optional<double> preferredFraction;

        bool operator==(const ColumnWidth &) const = default;
    };

    class Delegate {
        public:
        virtual ~Delegate() = default;

        // Returns the column shown on top after a collapse; `proposed` defaults to
        // Column::Secondary. The controllers of the columns after the one returned stay out of the
        // primary navigation controller and return when the split view expands.
        virtual Column
        topColumnForCollapsingToProposedTopColumn(SplitViewController &split, Column proposed) {
            return proposed;
        }

        virtual void willChangeToDisplayMode(SplitViewController &split, DisplayMode mode) {}

        virtual void willShowColumn(SplitViewController &split, Column column) {}

        virtual void willHideColumn(SplitViewController &split, Column column) {}

        virtual void didCollapse(SplitViewController &split) {}

        virtual void didExpand(SplitViewController &split) {}
    };

    SplitViewController();

    ~SplitViewController() override;

    // Sets the controller of a column. The columns are set before the split view's view loads.
    void setViewController(const std::shared_ptr<ViewController> &controller, Column column);

    // Returns the controller set for the column, not the navigation controller that wraps it.
    std::shared_ptr<ViewController> viewController(Column column) const;

    // The navigation controller that shows the column: the controller set for it, or the one wrapping it.
    std::shared_ptr<NavigationController> navigationController(Column column) const;

    using ViewController::navigationController;

    void setDelegate(const std::shared_ptr<Delegate> &delegate) {
        delegate_ = delegate;
    }

    // Whether the split view currently shows only the primary column's navigation controller.
    bool isCollapsed() const {
        return collapsed_;
    }

    // MARK: Columns

    // Never Automatic. It says nothing while collapsed.
    DisplayMode displayMode() const;

    DisplayMode preferredDisplayMode() const {
        return preferredDisplayMode_;
    }

    // One the behavior does not have becomes the one with as many columns.
    void setPreferredDisplayMode(DisplayMode mode, bool animated = false);

    // Never Automatic: the columns tile if they fit.
    SplitBehavior splitBehavior() const;

    SplitBehavior preferredSplitBehavior() const {
        return preferredBehavior_;
    }

    void setPreferredSplitBehavior(SplitBehavior behavior);

    bool isShowing(Column column) const;

    // Collapsed, they push and pop. Expanded, a column shows along with those between it and the secondary,
    // which is always there: showing it hides what covers it.
    void showColumn(Column column, bool animated = true);

    void hideColumn(Column column, bool animated = true);

    // Whether dragging from the leading edge brings a hidden column.
    bool presentsWithGesture() const {
        return presentsWithGesture_;
    }

    void setPresentsWithGesture(bool presents);

    // The button that shows and hides the columns. Automatically it is there if a gesture does the same.
    void setDisplayModeButtonVisibility(ButtonVisibility visibility);

    // Dragging the edge of a column changes its width between these, and hides it when it goes well below
    // the minimum. The secondary column only has a minimum, which the others give way to.
    const ColumnWidth &columnWidth(Column column) const;

    void setColumnWidth(ColumnWidth width, Column column);

    // Returns the primary column's width while expanded.
    double primaryColumnWidth() const {
        return widthOf(Column::Primary);
    }

    double supplementaryColumnWidth() const {
        return widthOf(Column::Supplementary);
    }

    void setPrimaryBackgroundStyle(BackgroundStyle style);

    // Shows `controller` as the secondary column's content. While expanded, it replaces the
    // secondary navigation controller's stack without animation; while collapsed, it is pushed
    // on the primary navigation controller in place of the secondary controllers shown there.
    // `controller` must not be a navigation controller.
    void showDetailViewController(const std::shared_ptr<ViewController> &controller);

    std::shared_ptr<ViewController> childForHomeIndicatorAutoHidden() const override;

    protected:
    void loadView() override;

    void viewDidLoad() override;

    void viewWillLayoutSubviews() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    std::vector<std::shared_ptr<ViewController>> childrenForAppearanceForwarding() const override;

    // Expanded, the sidebar's controllers take the margins of a root view as wide as the column (16 points
    // at 320 points wide); the secondary keeps the split view's margins.
    DirectionalEdgeInsets systemMinimumLayoutMarginsForChild(const ViewController &child) const override;

    private:
    class Interaction;
    class Edge;

    struct Slot {
        std::shared_ptr<ViewController> controller;
        std::shared_ptr<NavigationController> navigation;
        ColumnWidth width;
        // Where the user left it.
        std::optional<double> draggedWidth;
        // The line at its trailing side, which drags.
        std::shared_ptr<Edge> edge;
        std::shared_ptr<BarButtonItem> button;
        // While collapsed, its controllers pushed on the primary navigation controller; the first of them
        // in its stack marks where the column begins. Empty when the delegate kept a column before it on
        // top, which leaves its controllers in their own navigation controller.
        std::vector<std::shared_ptr<ViewController>> pushed;
    };

    Slot &slot(Column column) {
        return slots_[static_cast<size_t>(column)];
    }

    const Slot &slot(Column column) const {
        return slots_[static_cast<size_t>(column)];
    }

    // The columns before the secondary one, the first one to hide first.
    std::vector<Column> sidebars() const;

    // How many of them show. It is what the display modes differ in, for a given behavior.
    size_t shownCount() const;

    DisplayMode displayModeFor(size_t count) const;

    void setShownCount(size_t count, bool animated);

    // Adds the views of the columns that show and removes the others', telling their controllers.
    void updateColumns(size_t previous, bool animated);

    void animateColumns();

    void layoutColumns();

    double widthOf(Column column) const;

    void updateButtons(bool animated);

    void performButton();

    bool canPresentWithGesture() const;

    void handlePresentation(PanGestureRecognizer &pan);

    void handleResizing(PanGestureRecognizer &pan);

    // Collapses or expands the split view to match the horizontal size class. Waits while a column's
    // navigation controller is changing its stack; the next layout tries again.
    void updateLayoutEnvironment();

    void collapseColumns();

    void expandColumns();

    // The traits each column receives.
    void updateColumnTraits();

    bool showsSidebarBackground() const;

    // Adds the column's view or removes it, telling its controller it appears or disappears while the split
    // view is on screen.
    void setColumnVisible(Column column, bool visible);

    // While collapsed, the controllers of the column in the primary navigation controller's stack.
    std::vector<std::shared_ptr<ViewController>> pushedControllers(Column column) const;

    std::array<Slot, 3> slots_;
    std::weak_ptr<Delegate> delegate_;
    bool collapsed_ = false;
    DisplayMode preferredDisplayMode_ = DisplayMode::Automatic;
    SplitBehavior preferredBehavior_ = SplitBehavior::Automatic;
    // The last one laid out.
    std::optional<SplitBehavior> behavior_;
    // Without one, as many as the preferred display mode has.
    std::optional<size_t> shown_;
    // How far out the first column that shows is while a finger brings it.
    double departed_ = 0;
    bool changingColumns_ = false;
    uint64_t change_ = 0;
    bool presentsWithGesture_ = true;
    ButtonVisibility buttonVisibility_ = ButtonVisibility::Automatic;
    BackgroundStyle backgroundStyle_ = BackgroundStyle::Sidebar;
    std::shared_ptr<VisualEffectView> background_;
    std::shared_ptr<View> dimming_;
    std::shared_ptr<Interaction> interaction_;
    std::shared_ptr<PanGestureRecognizer> edgePan_;
};
} // namespace morphglass
