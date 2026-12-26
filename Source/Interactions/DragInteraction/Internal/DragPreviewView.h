//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Interactions/DragSession/DragSession.h"
#include "Morphglass/Interactions/TargetedPreview/TargetedPreview.h"
#include "Morphglass/Views/View/View.h"
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace morphglass {
class ImageView;
class Label;
class Window;
} // namespace morphglass

namespace morphglass::detail {
class PointerEffectPlatterView;

// What follows a drag: the lifted views in a pile, with a badge at the corner of the first. It covers the
// window and moves with a transform, so that what is animated within it is not disturbed.
// On the desktop it does not grow nor round its corners: it is a translucent copy with a small shadow, and
// text and symbols on their own cast none. Measured on macOS 27.
class DragPreviewView final : public View {
    public:
    // One for each item, or null for those that stay as they are.
    using Views = std::function<std::vector<std::shared_ptr<View>>()>;

    static std::shared_ptr<DragPreviewView> create(
        const std::shared_ptr<Window> &window,
        const std::vector<TargetedPreview> &previews,
        lightmorph::Point location
    );

    void lift();

    // Piles up the views and leaves what they came from in its place.
    void gather();

    void follow(lightmorph::Point location);

    void setBadge(DropOperation operation, size_t count);

    // On the desktop, what is seen over whoever would take the items, once they have been there for a moment.
    // Without a function they look again like what was lifted.
    void setViews(Views views);

    // Both remove it from the window at the end.
    void returnToSources(std::function<void()> completion);

    void
    dropInto(const std::vector<std::optional<TargetedPreview>> &places, std::function<void()> completion);

    protected:
    bool advanceAnimations(double timestamp) override;

    private:
    // Clips its content to corners whose radius animates.
    class RoundedView;

    struct Item {
        // Alive while it is dragged, although whoever has it removes it.
        std::shared_ptr<View> source;
        TargetedPreview preview;
        std::shared_ptr<View> platter;
        std::shared_ptr<View> shadow;
        std::shared_ptr<RoundedView> content;
        std::shared_ptr<PointerEffectPlatterView> portal;
        double liftedScale = 1;
        double liftedAlpha = 1;
        lightmorph::Point center;
        // What is seen in place of the content over whoever would take it.
        std::shared_ptr<View> change;
    };

    DragPreviewView() = default;

    void add(const TargetedPreview &preview);

    std::shared_ptr<View> makeShadow(lightmorph::Size size) const;

    void show(const std::vector<std::shared_ptr<View>> &views);

    // Shows the view, or what was lifted, in place of what is seen. Animatable. Returns what is no longer
    // seen and may go, if it is not what was lifted.
    std::shared_ptr<View> change(Item &item, const std::shared_ptr<View> &view);

    // Where a target is, in this view as it is now.
    std::optional<lightmorph::Point> centerOf(const PreviewTarget &target) const;

    void remove(std::function<void()> completion, bool returns, const std::function<void()> &animations);

    std::vector<Item> items_;
    std::shared_ptr<View> badge_;
    std::shared_ptr<Label> count_;
    std::shared_ptr<ImageView> symbol_;
    lightmorph::Point start_;
    lightmorph::Point translation_;
    std::optional<std::pair<DropOperation, size_t>> shown_;
    bool desktop_ = false;
    Views views_;
    // When to ask for the views.
    std::optional<double> due_;
};
} // namespace morphglass::detail
