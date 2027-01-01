//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/Dock/Dock.h"
#include "Scene/PortalLayer.h"
#include <functional>
#include <memory>

namespace morphglass::detail::dock {
// Where a view goes on its way to the Dock, in one space with it.
struct Pour {
    lightmorph::Rect window;
    lightmorph::Rect target;
    DockEdge edge = DockEdge::Bottom;
    DockMinimizeEffect effect = DockMinimizeEffect::Genie;

    static double duration(DockMinimizeEffect effect);

    // Where a point of the view is, which is in parts of its size, after some seconds.
    lightmorph::Point at(lightmorph::Point unit, double time) const;

    // Whether its near end is where it stays.
    bool arrives(double time) const;
};

// Shows a view live, with the size that the view has and room around it for its shadow.
class Replica final : public View {
    public:
    static std::shared_ptr<Replica> create(const std::shared_ptr<View> &source, double margin = 0);

    ~Replica() override;

    void setHidesSource(bool hides);

    private:
    std::shared_ptr<lightmorph::PortalLayer> portal_ = std::make_shared<lightmorph::PortalLayer>();
};

// A view that is in the Dock, or on its way. It is hidden where it was, and comes back when this goes.
class Minimized {
    public:
    Minimized(std::shared_ptr<View> view, DockMinimizeEffect effect);

    ~Minimized();

    Minimized(const Minimized &) = delete;
    Minimized &operator=(const Minimized &) = delete;

    void start(bool returns, std::function<void()> completion);

    bool isMoving() const {
        return stage_ != nullptr;
    }

    // Whether the Dock shows it, and the image of its item, which is there before it has all arrived.
    bool isShown() const {
        return isShown_;
    }

    bool showsImage() const {
        return showsImage_;
    }

    lightmorph::Size size() const {
        return view_->bounds().size;
    }

    const std::shared_ptr<Replica> &picture() const {
        return picture_;
    }

    // Tells whether it goes on. The target is in the coordinates of `dock`.
    bool advance(double time, const View &dock, lightmorph::Rect target, DockEdge edge);

    private:
    std::shared_ptr<View> view_;
    DockMinimizeEffect effect_;
    bool wasEnabled_;
    bool returns_ = false;
    bool isShown_ = false;
    bool showsImage_ = false;
    double start_ = -1;
    // Over the view where it was, while it moves.
    std::shared_ptr<Replica> stage_;
    std::shared_ptr<Replica> picture_;
    std::function<void()> completion_;
};
} // namespace morphglass::detail::dock
