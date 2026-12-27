//
//  Created by niihuel on 2026/12/24.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Images/Image.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
namespace detail::routePicker {
class RoutePickerContent;
class RoutePickerPanel;
class RoutePickerView;
class RoutePickerTransitioningDelegate;
} // namespace detail::routePicker

// An audio output offered by a route picker.
struct AudioRoute {
    std::string name;
    // Drawn as a template in the row's text color.
    std::shared_ptr<const Image> image;
    // 0 to 1; shown under the name when set.
    std::optional<double> batteryLevel;
    // 0 to 1.
    double volume = 0.5;
};

// The AirPlay menu of a music player: a glass card with the playing item and the available outputs, where
// the selected output's row is also its volume slider. Present it like any controller. The content around
// the card blurs progressively towards it, and a tap outside the card dismisses it.
// On a computer it is a popover out of the source view, with the volume above the outputs.
class RoutePickerController final : public ViewController {
    public:
    static std::shared_ptr<RoutePickerController>
    create(std::vector<AudioRoute> routes, size_t selectedIndex = 0);

    ~RoutePickerController() override;

    const std::vector<AudioRoute> &routes() const {
        return routes_;
    }

    size_t selectedIndex() const {
        return selectedIndex_;
    }

    // Replaces the outputs, as when one is discovered or disconnects. The user goes on dragging the volume of
    // an output that stays, by name, and selected: until they lift, theirs replaces the one in `routes`.
    void setRoutes(std::vector<AudioRoute> routes, size_t selectedIndex);

    void setNowPlaying(std::shared_ptr<const Image> artwork, std::string title, std::string artist);

    // Whether the waveform beside the title moves.
    void setPlaying(bool playing);

    // The button that opens the picker: the card centers on it horizontally, within the container's margins,
    // where the width is compact. Where it is regular the card is in the middle of the container. Set it
    // before presenting.
    void setSourceView(const std::shared_ptr<View> &view) {
        sourceView_ = view;
    }

    std::shared_ptr<View> sourceView() const {
        return sourceView_.lock();
    }

    // Called when the user chooses another output.
    void setSelectionHandler(std::function<void(size_t index)> handler) {
        selectionHandler_ = std::move(handler);
    }

    // Called while the user drags the selected output's volume.
    void setVolumeHandler(std::function<void(size_t index, double volume)> handler) {
        volumeHandler_ = std::move(handler);
    }

    protected:
    void loadView() override;

    private:
    friend class detail::routePicker::RoutePickerPanel;
    friend class detail::routePicker::RoutePickerView;

    RoutePickerController(std::vector<AudioRoute> routes, size_t selectedIndex);

    void selectRoute(size_t index);

    void changeVolume(size_t index, double volume);

    std::vector<AudioRoute> routes_;
    size_t selectedIndex_ = 0;
    std::shared_ptr<const Image> artwork_;
    std::string songTitle_;
    std::string artist_;
    bool playing_ = true;
    std::weak_ptr<View> sourceView_;
    std::function<void(size_t)> selectionHandler_;
    std::function<void(size_t, double)> volumeHandler_;
    std::shared_ptr<detail::routePicker::RoutePickerContent> content_;
    std::shared_ptr<detail::routePicker::RoutePickerTransitioningDelegate> transitioningDelegate_;
};
} // namespace morphglass
