//
//  FaceScanView.h
//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace lightmorph {
class ShapeLayer;
}

namespace morphglass {
// What has come of looking for a face.
enum class FaceScanState { Idle, Scanning, Recognized, Failed };

// A face between four corners, as that of Face ID, which is drawn in the tint color. It breathes while it
// looks. When the face is recognized its corners meet, turn as the hoops of a ball and close around a check
// mark, and when it is not, it shakes. It only shows what the app finds out: it has no camera.
class FaceScanView final : public View {
    public:
    // From one state to being at rest in the next. Scanning goes on until it is another.
    static constexpr double recognitionDuration = 0.95;
    static constexpr double failureDuration = 0.5;

    static std::shared_ptr<FaceScanView> create();

    ~FaceScanView() override;

    FaceScanState state() const {
        return state_;
    }

    // Without `animated`, or out of a window, it is there at once. The completion says whether it got to its
    // rest, and not to another state before that. Scanning has none, so it is called as it begins.
    void setState(FaceScanState state, bool animated = false, std::function<void(bool)> completion = {});

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    protected:
    bool isAccessibilityElementByDefault() const override {
        return true;
    }

    std::string defaultAccessibilityLabel() const override;

    std::string defaultAccessibilityValue() const override;

    AccessibilityTraits defaultAccessibilityTraits() const override;

    void layoutSubviews() override;

    void tintColorDidChange() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    void didMoveToWindow() override;

    bool advanceAnimations(double timestamp) override;

    private:
    // What is seen at one moment, in fractions.
    struct Look {
        // The corners until they meet, and their square until it is a circle.
        double joined = 0;
        double round = 0;
        double face = 1;
        // The turn of the hoops, which are seen between its ends.
        double spin = 0;
        double check = 0;
        double opacity = 1;
        double scale = 1;
        // To a side, of the width.
        double shift = 0;
    };

    FaceScanView();

    static Look lookOf(FaceScanState state, double elapsed, bool still);

    static Look between(const Look &from, const Look &to, double fraction);

    Look lookAt(double elapsed) const;

    // Ends what moves, there or where it was going.
    void settle(bool finished);

    void show(const Look &look);

    void updateColor();

    FaceScanState state_ = FaceScanState::Idle;
    Look shown_;
    double side_ = 0;
    // Where the last change of state found it.
    Look from_;
    std::optional<double> startTime_;
    bool moves_ = false;
    std::function<void(bool)> completion_;

    std::shared_ptr<lightmorph::Layer> glyph_;
    std::shared_ptr<lightmorph::ShapeLayer> frame_;
    std::shared_ptr<lightmorph::ShapeLayer> face_;
    std::shared_ptr<lightmorph::ShapeLayer> check_;
    // The hoops where they are, and where they were before.
    std::array<std::shared_ptr<lightmorph::ShapeLayer>, 7> hoops_;
};
} // namespace morphglass
