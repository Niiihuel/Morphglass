//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/Dock/Dock.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Source/Views/Dock/DockBalloon.h"
#include "Source/Views/Dock/DockLayout.h"
#include <functional>
#include <memory>
#include <vector>

namespace morphglass::detail::dock {
// Two strokes that go down and meet.
Shape chevronShape();

// What a stack of the Dock has, in a fan that bends to a side or in a grid on glass. It covers the window,
// and a press anywhere else closes it.
class StackView final : public View {
    public:
    struct Handlers {
        // An item, or none for the last one, which opens all of them.
        std::function<void(const std::string &)> selected;
        // It starts to close.
        std::function<void()> closes;
    };

    StackView(DockStack stack, Handlers handlers);

    void install();

    // The middle of the picture in the Dock and where the Dock's glass ends, in this view.
    void open(ScreenEdge edge, lightmorph::Point origin, double glassEnd, double size);

    void close();

    bool canBecomeFirstResponder() const override {
        return !closing_;
    }

    bool handleKeyEvent(const KeyEvent &event) override;

    protected:
    void layoutSubviews() override;

    bool advanceAnimations(double timestamp) override;

    private:
    class Entry;

    void select(const std::string &identifier);

    void addEntries(size_t count, size_t left);

    void layoutFan(double part, double alpha);

    void layoutGrid(double part, double alpha);

    DockStack stack_;
    Handlers handlers_;
    ScreenEdge edge_ = ScreenEdge::Bottom;
    lightmorph::Point origin_;
    double glassEnd_ = 0;
    double size_ = 64;
    bool isFan_ = false;
    bool closing_ = false;
    std::vector<std::shared_ptr<Entry>> entries_;
    std::shared_ptr<Balloon> panel_;
    std::shared_ptr<View> grid_;
    Ramp part_;
    Ramp alpha_;
    double time_ = 0;
};
} // namespace morphglass::detail::dock
