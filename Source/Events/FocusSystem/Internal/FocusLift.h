//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Events/FocusSystem/FocusSystem.h"
#include "Morphglass/Interactions/Interaction.h"
#include "Morphglass/Views/View/View.h"
#include <memory>
#include <optional>

namespace morphglass::detail {
// On a television, that of the row of a list that a control is in, which has the focus as a whole
// unless there is another control in it.
std::optional<FocusEffect> rowFocusEffect(const View &view);

// How a television shows the focus: the view comes closer, by its focusEffect(), and its content takes the
// light appearance over a white plate. The view's frame does not change.
class FocusLift final : public Interaction {
    public:
    // Goes on from the lift that the view has, if it is still going back from one.
    static std::shared_ptr<FocusLift> begin(const std::shared_ptr<View> &view);

    // Whether the view is in front of a plate, also when the focus is in something of its content.
    static bool isOnPlate(const View &view) {
        return view.takesLightAppearance_;
    }

    // What has the focus: the view of the interaction, or the one that it is a part of.
    std::shared_ptr<View> owner() const {
        return owner_.lock();
    }

    void setPressed(bool pressed);

    // Goes back and leaves the view.
    void end(bool animated);

    protected:
    bool advanceAnimations(double timestamp) override;

    void didMoveToWindow(const std::shared_ptr<Window> &, const std::shared_ptr<Window> &window) override;

    private:
    class Plate;

    struct Amounts {
        double growth = 0;
        double plate = 0;
        double shadowOpacity = 0;
        double shadowRadius = 0;
        double shadowOffset = 0;
    };

    void animateTo(const Amounts &target, double duration);

    Amounts lifted() const;

    void apply();

    void leave();

    void setTakesLightAppearance(bool takes);

    std::weak_ptr<View> owner_;
    std::shared_ptr<Plate> plate_;
    FocusEffect effect_;
    Amounts from_;
    Amounts shown_;
    Amounts target_;
    double duration_ = 0;
    std::optional<double> start_;
    bool ending_ = false;
};
} // namespace morphglass::detail
