//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/Axis.h"
#include "Morphglass/Views/View/View.h"
#include <map>

namespace morphglass {

// How a stack view sizes its views along its axis.
enum class StackViewDistribution {
    // At their fitting sizes. The one with the lowest content hugging priority takes the room left over, and
    // the one with the lowest compression resistance gives up what is missing.
    Fill,
    FillEqually,
    // In the proportions of their fitting sizes.
    FillProportionally,
    // At their fitting sizes, with the room left over shared by the gaps.
    EqualSpacing,
    // At their fitting sizes, with their centers equally far apart.
    EqualCentering
};

// How a stack view places its views across its axis. Leading and Trailing are the top and bottom of a
// horizontal stack, and the baselines apply to one only.
enum class StackViewAlignment { Fill, Leading, FirstBaseline, Center, Trailing, LastBaseline };

// Lays out its arranged subviews in a row or a column. A hidden one takes no room.
//
// A view takes the size its sizeThatFits returns. A plain view, which has none of its own, keeps the size it
// had when it was arranged, or the one its frame is set to later. After anything else that changes a view's
// size, call its invalidateIntrinsicContentSize; the kit's own views do.
class StackView : public View {
    public:
    static std::shared_ptr<StackView> create(const std::vector<std::shared_ptr<View>> &arrangedSubviews);

    // The arranged subviews are subviews too: removing one from the stack view stops arranging it, and
    // removeArrangedSubview leaves it a subview.
    const std::vector<std::shared_ptr<View>> &arrangedSubviews() const {
        return arranged_;
    }

    void addArrangedSubview(const std::shared_ptr<View> &view);

    // Moves the view when it is arranged already.
    void insertArrangedSubview(const std::shared_ptr<View> &view, size_t index);

    void removeArrangedSubview(const std::shared_ptr<View> &view);

    // Horizontal, the default, or Vertical.
    Axis axis() const {
        return axis_;
    }

    void setAxis(Axis axis);

    StackViewDistribution distribution() const {
        return distribution_;
    }

    void setDistribution(StackViewDistribution distribution);

    StackViewAlignment alignment() const {
        return alignment_;
    }

    void setAlignment(StackViewAlignment alignment);

    // The gap between views, at least when the distribution widens it.
    double spacing() const {
        return spacing_;
    }

    void setSpacing(double spacing);

    // Replaces the spacing after an arranged view; nullopt restores it.
    void setCustomSpacing(std::optional<double> spacing, const std::shared_ptr<View> &after);

    std::optional<double> customSpacing(const std::shared_ptr<View> &after) const;

    // Whether the views stay within the layout margins instead of the bounds.
    bool isLayoutMarginsRelativeArrangement() const {
        return marginsRelative_;
    }

    void setLayoutMarginsRelativeArrangement(bool relative);

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    protected:
    void layoutSubviews() override;

    void layoutMarginsDidChange() override;

    void subviewIntrinsicContentSizeDidChange(View &view) override;

    void willRemoveSubview(View &view) override;

    private:
    struct Arrangement {
        std::optional<double> spacingAfter;
        // The size of a view that has the same at any constraint, and the size it was given last.
        std::optional<lightmorph::Size> fixed;
        std::optional<lightmorph::Size> assigned;
    };

    struct Item {
        View *view = nullptr;
        // Lengths along the axis and across it.
        double length = 0;
        double breadth = 0;
        double position = 0;
        // To the next view.
        double spacing = 0;
    };

    void changed();

    lightmorph::Size fittingSize(View &view, lightmorph::Size available) const;

    // The views that show, placed along the axis within `length`, or at their fitting sizes without one, with
    // their breadths for `breadth`.
    std::vector<Item> arrange(std::optional<double> length, double breadth) const;

    std::vector<std::shared_ptr<View>> arranged_;
    mutable std::map<const View *, Arrangement> arrangements_;
    Axis axis_ = Axis::Horizontal;
    StackViewDistribution distribution_ = StackViewDistribution::Fill;
    StackViewAlignment alignment_ = StackViewAlignment::Fill;
    double spacing_ = 0;
    bool marginsRelative_ = false;
};
} // namespace morphglass
