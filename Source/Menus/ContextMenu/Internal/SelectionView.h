//
//  Created by ktiays on 2026/9/24.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Source/Animation/ViewAnimation/InProcessAnimationHost.h"
#include "Scene/VibrantColorMatrixFilter.h"
#include "Morphglass/Views/View/View.h"
#include <algorithm>
#include <memory>

namespace morphglass::detail::contextMenu {
// The highlight of a command on a glass: it darkens or lightens the glass by the same amount over any
// backdrop.
class SelectionView final : public View {
    public:
    // What it adds to the glass, or takes away.
    explicit SelectionView(float light = -0.12f, float dark = 0.11f) : light_(light), dark_(dark) {
        setUserInteractionEnabled(false);
        layer()->setName("ContextMenuSelection");
        layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        // View backgrounds do not follow the layer's corner radius; clipping rounds them.
        setClipsToBounds(true);
        layer()->setBackgroundColor({1, 1, 1, 1});
        layer()->setOpacity(0);
        matrix_->setBackdropAware(true);
        matrix_->setClampLimit(1);
        updateMatrix();
        layer()->setFilters({matrix_});
    }

    void moveTo(lightmorph::Rect frame, double cornerRadius) {
        const auto place = [&] {
            setFrame(frame);
            // Clamp the corner radius to half the shorter side (a 42 pt row becomes a capsule); corner
            // radius changes apply immediately since view animations do not animate corner radius.
            const double limit = std::max(0.0, std::min(frame.size.width, frame.size.height) / 2);
            layer()->setCornerRadius(std::clamp(cornerRadius, 0.0, limit));
        };
        if (alpha() < 0.01) {
            View::performWithoutAnimation(place);
        } else {
            detail::animateUsingSpringBehavior({1.0, 0.12}, false, place);
        }
        shown_ = true;
        detail::animateUsingSpringBehavior({1.0, 0.3}, false, [&] { setAlpha(1); });
    }

    void hide() {
        shown_ = false;
        detail::animateUsingSpringBehavior({1.0, 0.3}, false, [&] { setAlpha(0); });
    }

    // Clears the highlight immediately without a fade (used during dismissal).
    void hideImmediately() {
        shown_ = false;
        View::performWithoutAnimation([&] { setAlpha(0); });
    }

    bool isShown() const {
        return shown_;
    }

    protected:
    void traitCollectionDidChange(const TraitCollection &previous) override {
        View::traitCollectionDidChange(previous);
        updateMatrix();
    }

    private:
    void updateMatrix() {
        lightmorph::ColorMatrix matrix;
        matrix.m15 = matrix.m25 = matrix.m35 =
            traitCollection().userInterfaceStyle == UserInterfaceStyle::Dark ? dark_ : light_;
        matrix_->setColorMatrix(matrix);
    }

    std::shared_ptr<lightmorph::VibrantColorMatrixFilter> matrix_ =
        std::make_shared<lightmorph::VibrantColorMatrixFilter>();
    float light_;
    float dark_;
    bool shown_ = false;
};
} // namespace morphglass::detail::contextMenu
