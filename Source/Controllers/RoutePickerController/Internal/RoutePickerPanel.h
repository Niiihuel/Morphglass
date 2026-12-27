//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include <memory>
#include <string>
#include <vector>

namespace morphglass {
class RoutePickerController;
class ScrollView;
class Slider;

namespace detail::routePicker {
// What a route picker shows, which follows the controller's outputs.
class RoutePickerContent {
    public:
    virtual ~RoutePickerContent() = default;

    virtual void reloadNowPlaying() {}

    virtual void reloadRoutes() = 0;

    virtual void showSelection(size_t selectedIndex) = 0;
};

// That of a computer, in a popover: the volume of the output in use above the outputs.
class RoutePickerPanel final : public View, public RoutePickerContent {
    public:
    explicit RoutePickerPanel(std::weak_ptr<RoutePickerController> controller);

    ~RoutePickerPanel() override;

    // Subviews are added once the view is owned by a shared pointer.
    void install();

    void reloadRoutes() override;

    void showSelection(size_t selectedIndex) override;

    protected:
    void layoutSubviews() override;

    private:
    class Row;

    std::weak_ptr<RoutePickerController> controller_;
    std::shared_ptr<Slider> volume_;
    std::shared_ptr<View> line_;
    std::shared_ptr<ScrollView> list_;
    std::vector<std::shared_ptr<Row>> rows_;
    // The output whose volume is dragged, which a new list may not have or may not have in use.
    std::string dragged_;
};
} // namespace detail::routePicker
} // namespace morphglass
