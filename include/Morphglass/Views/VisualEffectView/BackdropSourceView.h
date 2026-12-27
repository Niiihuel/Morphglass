//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include <memory>
#include <string>

namespace morphglass {

// What the glass and the system materials of a backdrop group have behind them, which is not drawn: for a
// transparent window that knows what is behind itself, such as a picture of the desktop. It goes beneath
// everything else that the window draws, and inside views without an alpha or a mask.
class BackdropSourceView final : public View {
    public:
    // The name that `VisualEffectView` and `PopoverPresentationController` take.
    static std::shared_ptr<BackdropSourceView> create(const std::string &groupName);

    const std::shared_ptr<View> &contentView() const {
        return contentView_;
    }

    protected:
    void layoutSubviews() override;

    private:
    BackdropSourceView() = default;

    std::shared_ptr<View> contentView_ = std::make_shared<View>();
    std::shared_ptr<View> captures_ = std::make_shared<View>();
    std::shared_ptr<View> eraser_ = std::make_shared<View>();
};

} // namespace morphglass
