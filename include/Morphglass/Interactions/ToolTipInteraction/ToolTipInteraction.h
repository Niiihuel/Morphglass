//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Interactions/Interaction.h"
#include <memory>
#include <optional>
#include <string>

namespace morphglass {
class HoverGestureRecognizer;
class Timer;

// Tells what its view does, beside a pointer that stays over it.
class ToolTipInteraction final : public Interaction {
    public:
    explicit ToolTipInteraction(std::string toolTip) : toolTip_(std::move(toolTip)) {}

    ~ToolTipInteraction() override;

    const std::string &toolTip() const {
        return toolTip_;
    }

    // Empty shows nothing.
    void setToolTip(std::string toolTip);

    bool isToolTipVisible() const {
        return tip_ != nullptr;
    }

    void willMoveToView(const std::shared_ptr<View> &view) override;

    void didMoveToView(const std::shared_ptr<View> &view) override;

    protected:
    void didMoveToWindow(
        const std::shared_ptr<Window> &oldWindow, const std::shared_ptr<Window> &newWindow
    ) override;

    private:
    void hovered(HoverGestureRecognizer &gesture);

    void show();

    void hide();

    std::string toolTip_;
    // In the window.
    lightmorph::Point pointer_;
    std::shared_ptr<HoverGestureRecognizer> hover_;
    std::shared_ptr<Timer> timer_;
    std::shared_ptr<View> tip_;
};
} // namespace morphglass
