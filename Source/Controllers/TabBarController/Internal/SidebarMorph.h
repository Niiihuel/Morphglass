//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Source/Animation/Morph/MagicMorphLayer/MagicMorphLayer.h"
#include "Source/Glass/GlassGroupView/GlassGroupView.h"
#include "Morphglass/Animation/SpringState.h"
#include "Morphglass/Views/View/View.h"
#include <functional>
#include <optional>

namespace morphglass {
class VisualEffectView;

namespace detail {
// The glass of the bar at the top as it becomes the sidebar, and back, with the contents of both.
// It goes to the width of the sidebar at the bar's place first, and then to its height.
class SidebarMorph final : public View {
    public:
    // What it is at one end.
    struct End {
        lightmorph::Rect frame;
        double cornerRadius = 0;
        // Shown through the morph, and hidden in place, while it runs. Its size is the frame's.
        std::shared_ptr<View> content;
        // It has the material of a sidebar and not glass.
        bool isFlat = false;
    };

    SidebarMorph();

    // From where it is, when it runs already. The completion of an earlier start is not called then.
    void start(End bar, End sidebar, bool opens, std::function<void()> completion);

    protected:
    bool advanceAnimations(double timestamp) override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    private:
    void update();

    std::shared_ptr<glass::GlassGroupView> glass_;
    std::shared_ptr<VisualEffectView> material_;
    morph::MagicMorphLayer contents_;
    End bar_;
    End sidebar_;
    // Both 0 at the bar and 1 at the sidebar.
    SpringState across_;
    SpringState down_;
    bool opens_ = false;
    // Until the second one starts.
    double delay_ = 0;
    std::optional<double> time_;
    std::function<void()> completion_;
};
} // namespace detail
} // namespace morphglass
