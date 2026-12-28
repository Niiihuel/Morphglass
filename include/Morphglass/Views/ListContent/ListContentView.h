//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ListContent/ListContentConfiguration.h"

namespace morphglass {
// Renders a ListContentConfiguration: the image at the leading margin, with primary and secondary
// text beside it (stacked or side by side), centered vertically as a block.
class ListContentView final : public View, public ContentView {
    public:
    explicit ListContentView(ListContentConfiguration configuration);

    std::shared_ptr<const ContentConfiguration> configuration() const override;

    void setConfiguration(std::shared_ptr<const ContentConfiguration> configuration) override;

    bool supportsConfiguration(const ContentConfiguration &configuration) const override;

    const ListContentConfiguration &listConfiguration() const {
        return configuration_;
    }

    // The frame of the text label in the view's bounds, where list separators start.
    lightmorph::Rect textLayoutFrame() const;

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    protected:
    void layoutSubviews() override;

    void tintColorDidChange() override;

    private:
    struct Layout {
        lightmorph::Rect image;
        lightmorph::Rect text;
        lightmorph::Rect secondaryText;
        lightmorph::Size block;
        double height = 0;
    };

    void applyConfiguration();

    EdgeInsets effectiveMargins() const;

    // Computes element frames for the available width and proposed height, optionally placing subviews.
    Layout computeLayout(double width, double proposedHeight, bool place) const;

    ListContentConfiguration configuration_;
    std::shared_ptr<ImageView> imageView_;
    std::shared_ptr<Label> textLabel_;
    std::shared_ptr<Label> secondaryTextLabel_;
};
} // namespace morphglass
