//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/Presentation/PresentationController.h"
#include "Morphglass/Views/View/EdgeInsets.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace morphglass {
class BarButtonItem;
class PopoverPresentationController;
class VisualEffect;

namespace detail::popover {
class BackdropView;
class SourceObserver;
class PopoverView;
class TransitionAnimator;
void openAsPanel(PopoverPresentationController &popover);
} // namespace detail::popover

class SheetPresentationController;

// Where a popover's arrow points: Up is a popover below its source. None has no arrow, and its popover is
// centered on the source.
enum class PopoverArrowDirection : unsigned { None = 0, Up = 1, Down = 2, Left = 4, Right = 8, Any = 15 };

constexpr PopoverArrowDirection operator|(PopoverArrowDirection a, PopoverArrowDirection b) {
    return static_cast<PopoverArrowDirection>(static_cast<unsigned>(a) | static_cast<unsigned>(b));
}

// The edge that a popover without an arrow has in line with its source's.
enum class PopoverPanelAlignment { Leading, Trailing };

// Presents a controller on glass, with an arrow that points at what it is about. Set the source before
// presenting; the size is the controller's preferredContentSize, or what its view fits, and the arrow is
// beyond it. A change of that size is animated.
class PopoverPresentationController final : public PresentationController {
    public:
    class Delegate {
        public:
        virtual ~Delegate() = default;

        // Whether a tap outside may dismiss it. Not asked while the controller is modal in presentation.
        virtual bool popoverPresentationControllerShouldDismiss(PopoverPresentationController &) {
            return true;
        }

        // After a tap outside dismissed it.
        virtual void popoverPresentationControllerDidDismiss(PopoverPresentationController &) {}
    };

    PopoverPresentationController(
        std::shared_ptr<ViewController> presented, std::shared_ptr<ViewController> presenting
    );

    ~PopoverPresentationController() override;

    // Or the source item's view.
    std::shared_ptr<View> sourceView() const;

    void setSourceView(const std::shared_ptr<View> &view);

    // A bar's button: its glass becomes the popover, which has no arrow then. On a Mac it is as any view.
    std::shared_ptr<BarButtonItem> sourceItem() const {
        return sourceItem_.lock();
    }

    void setSourceItem(const std::shared_ptr<BarButtonItem> &item);

    // In the source view's coordinates; its bounds when unset.
    std::optional<lightmorph::Rect> sourceRect() const {
        return sourceRect_;
    }

    void setSourceRect(std::optional<lightmorph::Rect> rect);

    PopoverArrowDirection permittedArrowDirections() const {
        return permitted_;
    }

    void setPermittedArrowDirections(PopoverArrowDirection directions);

    // The one in use while presented.
    PopoverArrowDirection arrowDirection() const;

    // Makes it a panel, as those that open from the menu bar of a Mac: without an arrow, right below its
    // source with an edge in line with it, or above if there is no room below. The layout margins move it in.
    // The permitted arrow directions have no effect then. Set it before the presentation.
    std::optional<PopoverPanelAlignment> panelAlignment() const {
        return panelAlignment_;
    }

    void setPanelAlignment(std::optional<PopoverPanelAlignment> alignment);

    // Of the popover, in place of the system's.
    std::optional<double> cornerRadius() const {
        return cornerRadius_;
    }

    void setCornerRadius(std::optional<double> radius);

    // Between the popover and the edges of the safe area.
    EdgeInsets popoverLayoutMargins() const {
        return margins_;
    }

    void setPopoverLayoutMargins(EdgeInsets margins);

    // Its material, the arrow included, in place of the glass that null is.
    const std::shared_ptr<const VisualEffect> &backgroundEffect() const {
        return backgroundEffect_;
    }

    void setBackgroundEffect(std::shared_ptr<const VisualEffect> effect);

    // False for what has a material of its own in each of its parts, as the controls of a Mac.
    bool showsBackground() const {
        return showsBackground_;
    }

    void setShowsBackground(bool shows);

    // The backdrop group of its glass or its material, as `VisualEffectView`'s, for one that opens over a
    // `BackdropSourceView`. Set it before the presentation.
    const std::optional<std::string> &backdropGroupName() const {
        return backdropGroupName_;
    }

    void setBackdropGroupName(std::optional<std::string> name) {
        backdropGroupName_ = std::move(name);
    }

    // Whether it presents as a sheet where the width is compact, which it does by default.
    bool adaptsToSheet() const {
        return adaptsToSheet_;
    }

    void setAdaptsToSheet(bool adapts) {
        adaptsToSheet_ = adapts;
    }

    // Prepares the sheet it becomes, such as its detents, before it is presented.
    void setSheetConfiguration(std::function<void(SheetPresentationController &)> configuration) {
        sheetConfiguration_ = std::move(configuration);
    }

    const std::function<void(SheetPresentationController &)> &sheetConfiguration() const {
        return sheetConfiguration_;
    }

    void setDelegate(const std::shared_ptr<Delegate> &delegate) {
        delegate_ = delegate;
    }

    std::shared_ptr<Delegate> delegate() const {
        return delegate_.lock();
    }

    bool dismissForEscape() override;

    // Unless it is modal. On a Mac what is beneath scrolls with the popover at its source, and a press there
    // closes it and does what it does. Elsewhere a tap only closes it, and what is beneath scrolls with the
    // finger or the wheel that closes it.
    bool isPassthrough() const override;

    bool dimsTint() const override;

    std::shared_ptr<View> presentedView() const override;

    lightmorph::Rect frameOfPresentedViewInContainerView() const override;

    bool shouldRemovePresentersView() const override {
        return false;
    }

    void presentationTransitionWillBegin() override;

    void presentationTransitionDidEnd(bool completed) override;

    void dismissalTransitionWillBegin() override;

    void dismissalTransitionDidEnd(bool completed) override;

    void changePreferredContentSize(const std::function<void()> &change) override;

    void containerViewWillLayoutSubviews() override;

    std::shared_ptr<AnimatedTransitioning> preferredAnimationController(bool presenting) override;

    private:
    friend class detail::popover::TransitionAnimator;
    friend class detail::popover::SourceObserver;
    friend void detail::popover::openAsPanel(PopoverPresentationController &);

    // Without an arrow, though it opens from its source.
    bool isPanel() const {
        return panel_ || panelAlignment_;
    }

    // On a Mac a panel does not grow out of its source.
    bool fades() const;

    std::optional<double> shownCornerRadius() const;

    struct Placement {
        // With the arrow.
        lightmorph::Rect frame;
        PopoverArrowDirection direction = PopoverArrowDirection::Up;
        // Where it comes out of the source, which is where the arrow ends.
        lightmorph::Point anchor;

        bool operator==(const Placement &) const = default;
    };

    // The source in the container, which is where the popover opens from: what its scroll views show of it,
    // or the edge it left through.
    struct Source {
        lightmorph::Rect frame;
        bool isShown = true;
    };

    Source source() const;

    void keepBeneathInteractive();

    void sourceDidMove();

    // Whether a press at a point of the window is on what is beneath.
    bool isBeneath(lightmorph::Point point) const;

    Placement placement() const;

    Placement panelPlacement(lightmorph::Size size, const EdgeInsets &edges) const;

    // Over the glass that becomes it.
    Placement morphPlacement(lightmorph::Size size, const EdgeInsets &edges) const;

    void invalidateLayout();

    // From closed, at zero, to open.
    void apply(double progress);

    void place(const Placement &placement, double progress);

    bool dismissFromOutside();

    std::weak_ptr<View> sourceView_;
    std::weak_ptr<BarButtonItem> sourceItem_;
    std::optional<lightmorph::Rect> sourceRect_;
    // Without an arrow, over part of its source.
    bool panel_ = false;
    std::optional<PopoverPanelAlignment> panelAlignment_;
    std::optional<double> cornerRadius_;
    PopoverArrowDirection permitted_ = PopoverArrowDirection::Any;
    EdgeInsets margins_{10, 10, 10, 10};
    std::shared_ptr<const VisualEffect> backgroundEffect_;
    bool showsBackground_ = true;
    std::optional<std::string> backdropGroupName_;
    bool adaptsToSheet_ = true;
    std::function<void(SheetPresentationController &)> sheetConfiguration_;
    std::weak_ptr<Delegate> delegate_;
    mutable std::shared_ptr<detail::popover::PopoverView> view_;
    double progress_ = 1;
    // The one it was last put at, which an animation may be on its way to.
    std::optional<Placement> placed_;
    // It stays at this side of its source while it follows it, if there is room.
    std::optional<PopoverArrowDirection> side_;
    std::shared_ptr<detail::popover::SourceObserver> observer_;
    // Where it was, in the container.
    mutable std::optional<lightmorph::Rect> lastSource_;
    std::shared_ptr<detail::popover::BackdropView> backdrop_;
};
} // namespace morphglass
