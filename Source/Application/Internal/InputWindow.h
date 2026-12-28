//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Application/Window.h"
#include <memory>

namespace morphglass::detail {
// The window of what goes over the system's keyboard and in its place, for the text that is being typed.
class InputWindow final : public Window {
    public:
    // That of the keyboard's own spring, measured in iOS 26 and 27: critically damped, of stiffness 555.
    static constexpr double keyboardResponse = 0.2667;

    InputWindow();

    // Shows those of the first responder, once the window is laid out. The ones before go away with the
    // keyboard's motion. Returns whether they are others.
    bool
    setContent(const std::shared_ptr<View> &inputView, const std::shared_ptr<View> &accessory, bool animated);

    bool hasInputView() const {
        return keyboard_.view != nullptr;
    }

    bool hasContent() const {
        return keyboard_.view || bar_.view;
    }

    // How much of the scene's bottom is covered, up to the top of the bar.
    double coveredHeight() const;

    // Where the system's keyboard ends, or its bars without one.
    void setBottom(double height);

    // The page takes what the views leave.
    std::shared_ptr<View> hitTest(lightmorph::Point point) override;

    protected:
    void layoutSubviews() override;

    private:
    class Panel;

    // A view of the application's and what it moves in.
    struct Item {
        std::shared_ptr<View> view;
        std::shared_ptr<Panel> panel;
        double height = 0;
    };

    // `hidden` is where it comes from and goes to.
    void replace(Item &item, const std::shared_ptr<View> &view, double hidden, bool animated);

    Item keyboard_;
    Item bar_;
    double bottom_ = 0;
};
} // namespace morphglass::detail
