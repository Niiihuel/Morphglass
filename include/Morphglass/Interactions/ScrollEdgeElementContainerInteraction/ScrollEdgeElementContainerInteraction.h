//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Events/PointerEvent.h"
#include "Morphglass/Interactions/Interaction.h"
#include <memory>

namespace morphglass {
class ScrollView;

// For a view that floats over the top or the bottom of a scroll view, with controls, labels, images or glass
// in it. The edge effect of the scroll view reaches as far as they do, so that the content fades under them.
// It follows the container; views that move within it are noticed when the scroll view scrolls or is laid
// out.
class ScrollEdgeElementContainerInteraction final : public Interaction {
    public:
    // Throws std::invalid_argument for an edge that is neither the top nor the bottom.
    explicit ScrollEdgeElementContainerInteraction(
        const std::shared_ptr<ScrollView> &scrollView = nullptr, ScreenEdge edge = ScreenEdge::Bottom
    );

    ~ScrollEdgeElementContainerInteraction() override;

    // Held weakly.
    std::shared_ptr<ScrollView> scrollView() const {
        return scrollView_.lock();
    }

    void setScrollView(const std::shared_ptr<ScrollView> &scrollView);

    ScreenEdge edge() const {
        return edge_;
    }

    void setEdge(ScreenEdge edge);

    void willMoveToView(const std::shared_ptr<View> &view) override;

    void didMoveToView(const std::shared_ptr<View> &view) override;

    protected:
    bool advanceAnimations(double timestamp) override;

    private:
    std::weak_ptr<ScrollView> scrollView_;
    ScreenEdge edge_;
    bool updates_ = false;
};
} // namespace morphglass
