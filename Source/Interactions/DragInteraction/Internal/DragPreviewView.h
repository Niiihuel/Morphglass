//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "UiUi/Interactions/DragSession/DragSession.h"
#include "UiUi/Interactions/TargetedPreview/TargetedPreview.h"
#include "UiUi/Views/View/View.h"
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace uiui {
class ImageView;
class Label;
class Window;
} // namespace uiui

namespace uiui::detail {
class PointerEffectPlatterView;

// What follows a drag: the lifted views in a pile, with a badge at the corner of the first. It covers the
// window and moves with a transform, so that what is animated within it is not disturbed.
class DragPreviewView final : public View {
    public:
    static std::shared_ptr<DragPreviewView> create(
        const std::shared_ptr<Window> &window,
        const std::vector<TargetedPreview> &previews,
        ipr::Point location
    );

    void lift();

    // Piles up the views and leaves what they came from in its place.
    void gather();

    void follow(ipr::Point location);

    void setBadge(DropOperation operation, size_t count);

    // Both remove it from the window at the end.
    void returnToSources(std::function<void()> completion);

    void
    dropInto(const std::vector<std::optional<TargetedPreview>> &places, std::function<void()> completion);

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
    };

    DragPreviewView() = default;

    void add(const TargetedPreview &preview);

    // Where a target is, in this view as it is now.
    std::optional<ipr::Point> centerOf(const PreviewTarget &target) const;

    void remove(std::function<void()> completion, const std::function<void()> &animations);

    std::vector<Item> items_;
    std::shared_ptr<View> badge_;
    std::shared_ptr<Label> count_;
    std::shared_ptr<ImageView> symbol_;
    ipr::Point start_;
    ipr::Point translation_;
    std::optional<std::pair<DropOperation, size_t>> shown_;
};
} // namespace uiui::detail
