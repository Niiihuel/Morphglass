//
//  FaceEnrollmentView.h
//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include <array>
#include <memory>
#include <optional>
#include <string>

namespace lightmorph {
class ShapeLayer;
}

namespace morphglass {
// What shows a person that their face is being learned, as when Face ID is set up: the picture of the camera
// in a circle, with marks around it that fill as the head turns to each side. The app gives the picture and
// says which sides it has.
class FaceEnrollmentView final : public View {
    public:
    static constexpr size_t sectorCount = 8;

    static std::shared_ptr<FaceEnrollmentView> create();

    ~FaceEnrollmentView() override;

    // For the picture. It is cut in a circle.
    const std::shared_ptr<View> &contentView() const {
        return content_;
    }

    // Clockwise from the one at the top.
    bool isCaptured(size_t sector) const {
        return captured_.at(sector);
    }

    void setCaptured(size_t sector, bool captured, bool animated = false);

    size_t capturedCount() const;

    // A check mark in a whole circle takes the place of the picture and the marks.
    bool isFinished() const {
        return finished_;
    }

    void setFinished(bool finished, bool animated = false);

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
    static constexpr size_t markCount = 72;

    FaceEnrollmentView();

    // What a mark is on its way to.
    double goal(size_t mark) const;

    void change(bool animated);

    void show();

    std::array<bool, sectorCount> captured_{};
    bool finished_ = false;
    // How much of each mark is filled, and how much of the end is seen.
    std::array<double, markCount> filled_{};
    double end_ = 0;
    std::optional<double> lastTime_;

    std::shared_ptr<View> content_;
    std::shared_ptr<lightmorph::Layer> ring_;
    std::array<std::shared_ptr<lightmorph::Layer>, markCount> marks_;
    std::shared_ptr<lightmorph::ShapeLayer> circle_;
    std::shared_ptr<lightmorph::ShapeLayer> check_;
};
} // namespace morphglass
