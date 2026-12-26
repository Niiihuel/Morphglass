//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/Axis.h"
#include "Morphglass/Views/View/View.h"
#include <optional>
#include <vector>

namespace morphglass {
class PanGestureRecognizer;

// Views side by side, or one above the other, with dividers that drag. They keep their parts of the whole as
// it changes size.
class SplitView : public View {
    public:
    struct Pane {
        std::shared_ptr<View> view;
        double minimumLength = 60;
        std::optional<double> maximumLength = std::nullopt;
        // What it begins with. Panes without one share the rest.
        std::optional<double> length = std::nullopt;
    };

    // Horizontal puts the panes side by side, from the leading edge. Throws std::invalid_argument for a pane
    // without a view, or an axis that is not one.
    static std::shared_ptr<SplitView> create(Axis axis, std::vector<Pane> panes);

    Axis axis() const {
        return axis_;
    }

    const std::vector<Pane> &panes() const {
        return panes_;
    }

    // How long each pane is.
    std::vector<double> lengths() const;

    // Moves the divider after a pane, as far as the panes on both sides let it.
    void setLength(size_t pane, double length);

    // Called when the user drags a divider.
    void setResizeHandler(std::function<void()> handler) {
        handler_ = std::move(handler);
    }

    protected:
    void layoutSubviews() override;

    private:
    struct Divider {
        std::shared_ptr<View> handle;
        std::shared_ptr<View> line;
    };

    void install(Axis axis, std::vector<Pane> panes);

    void dragged(PanGestureRecognizer &pan);

    // The room for the panes.
    double room() const;

    Axis axis_ = Axis::Horizontal;
    std::vector<Pane> panes_;
    std::vector<Divider> dividers_;
    // The parts of the panes, which need not add up to anything. Empty until the first layout.
    std::vector<double> parts_;
    double draggedLength_ = 0;
    std::function<void()> handler_;
};
} // namespace morphglass
