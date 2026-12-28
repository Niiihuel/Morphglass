//
//  Created by ktiays on 2026/9/20.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once
#include "Morphglass/Views/View/View.h"
#include "Morphglass/Views/Control/Control.h"

namespace morphglass {
struct TabBarItem;
}

namespace morphglass::detail::tabBar {
class ContentView : public View {
    public:
    ContentView();

    ~ContentView() override;

    void setItems(const std::vector<TabBarItem> &items);

    std::vector<std::shared_ptr<Control>> itemViews() const;

    void layoutItems(
        const std::vector<lightmorph::Rect> &frames,
        const std::vector<double> &presences,
        double minimization,
        double scale,
        std::optional<size_t> remaining,
        lightmorph::Point middle
    );

    void updateSelection(double lift);

    // Over the white plate of a television's focus the selected one is black.
    void setOnPlate(bool onPlate);

    std::shared_ptr<lightmorph::Layer> contentCutoutContainer() const;

    std::shared_ptr<lightmorph::Layer> selectedContent() const;

    protected:
    void layoutSubviews() override;

    void didMoveToWindow() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    void tintColorDidChange() override;

    private:
    void resetCapture();

    void updateAppearance();

    bool onPlate_ = false;

    struct Storage;
    std::unique_ptr<Storage> storage_;
};
} // namespace morphglass::detail::tabBar
