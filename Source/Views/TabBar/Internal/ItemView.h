//
//  Created by ktiays on 2026/9/20.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once
#include "Morphglass/Views/Control/Control.h"

namespace morphglass {
struct TabBarItem;
}

namespace morphglass::detail::tabBar {
class ItemView : public Control {
    public:
    explicit ItemView(const TabBarItem &item);

    ~ItemView() override;

    std::shared_ptr<lightmorph::Layer> normalTemplate() const {
        return normalTemplate_;
    }

    std::shared_ptr<lightmorph::Layer> selectedTemplate() const {
        return selectedTemplate_;
    }

    // The image without the title, over which the selected template fades as the bar minimizes.
    std::shared_ptr<lightmorph::Layer> minimizedTemplate() const {
        return minimizedTemplate_;
    }

    void setLift(double lift);

    // From 0, out of the page, to 1. The minimization that follows shows it.
    void setPresence(double presence) {
        presence_ = presence;
    }

    // As the bar minimizes the items fade with their row at its scale, and the image of the one that remains
    // leaves it for `middle`, that of the circle.
    void setMinimization(double progress, lightmorph::Point middle, double scale, bool remains);

    protected:
    // The bar gives them, and chooses them.
    bool isAccessibilityElementByDefault() const override {
        return false;
    }

    void layoutSubviews() override;

    void stateDidChange() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    private:
    void updateScale();

    std::shared_ptr<lightmorph::Layer> normalTemplate_;
    std::shared_ptr<lightmorph::Layer> selectedTemplate_;
    std::shared_ptr<lightmorph::Layer> minimizedTemplate_ = std::make_shared<lightmorph::Layer>();
    double minimization_ = 0;
    double scale_ = 1;
    double lift_ = 0;
    bool remains_ = false;
    double presence_ = 1;
    lightmorph::Point middle_;
    std::string title_;
    lightmorph::Size titleSize_;
    double titleScale_ = 0;
    bool hasSelectedContent_ = false;
};
} // namespace morphglass::detail::tabBar
