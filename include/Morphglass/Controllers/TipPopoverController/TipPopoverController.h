//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/Presentation/PopoverPresentationController.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Tips/Tip.h"

namespace morphglass {
// A tip in a popover next to what it is about. Present it while the tip is available: it goes when the tip is
// not anymore, and a tap outside closes the tip.
class TipPopoverController final : public ViewController, public PopoverPresentationController::Delegate {
    public:
    static std::shared_ptr<TipPopoverController>
    create(std::shared_ptr<Tip> tip, const std::shared_ptr<View> &sourceView);

    ~TipPopoverController() override;

    const std::shared_ptr<Tip> &tip() const {
        return tip_;
    }

    void popoverPresentationControllerDidDismiss(PopoverPresentationController &controller) override;

    protected:
    void loadView() override;

    private:
    void leaveIfNeeded();

    std::shared_ptr<Tip> tip_;
    uint64_t handler_ = 0;
};
} // namespace morphglass
