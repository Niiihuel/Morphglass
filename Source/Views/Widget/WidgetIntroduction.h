//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include <functional>

namespace morphglass {
class ShapeView;
class Timer;
} // namespace morphglass

namespace morphglass::detail::widget {
// The card over the gallery's suggestions that tells how to put a widget on the desktop, with a drawing of it
// that repeats. Its button puts it away.
class Introduction final : public View {
    public:
    // Its button goes out of the card's corner by `overhang`.
    static constexpr double overhang = 4;
    static constexpr lightmorph::Size size{473 + overhang, 160 + overhang};

    static std::shared_ptr<Introduction> create(std::function<void()> close);

    ~Introduction() override;

    protected:
    void didMoveToWindow() override;

    private:
    void install(std::function<void()> close);

    void installScene(const std::shared_ptr<View> &scene);

    void wait();

    // What happens next in the drawing.
    void play();

    void moveTile(lightmorph::Point middle, bool isInGallery);

    std::shared_ptr<View> gallery_;
    std::shared_ptr<View> picture_;
    std::shared_ptr<ShapeView> tile_;
    std::shared_ptr<ShapeView> place_;
    std::shared_ptr<ShapeView> pointer_;
    std::shared_ptr<Timer> timer_;
    size_t step_ = 0;
};
} // namespace morphglass::detail::widget
