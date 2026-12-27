//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Colors/Color.h"
#include "Morphglass/Views/View/View.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

namespace morphglass::detail::nowPlaying {
// Bars that rise and fall while the item plays, and rest as dots otherwise. The symbol catalog's waveform is
// a still image.
class WaveformView final : public View {
    public:
    static constexpr lightmorph::Size size{20, 20};

    WaveformView() {
        setUserInteractionEnabled(false);
    }

    void install() {
        for (auto &bar : bars_) {
            bar = std::make_shared<View>();
            bar->setBackgroundColor(Color::white());
            bar->layer()->setCornerRadius(barWidth / 2);
            addSubview(bar);
        }
    }

    void setPlaying(bool playing) {
        playing_ = playing;
        setNeedsAnimationUpdate();
    }

    protected:
    void didMoveToWindow() override {
        View::didMoveToWindow();
        // The material the glass gives the artist's name.
        if (const auto material = Color::secondaryLabel().resolvedMaterial(traitCollection())) {
            setContentEffects({*material});
        }
        setNeedsAnimationUpdate();
    }

    bool advanceAnimations(double timestamp) override {
        const bool pending = View::advanceAnimations(timestamp);
        static constexpr std::array<double, barCount> lows{0.05, 0.07, 0.3, 0.12, 0.09, 0.06};
        static constexpr std::array<double, barCount> highs{0.6, 0.55, 0.85, 0.95, 0.76, 0.5};
        static constexpr std::array<double, barCount> speeds{2.3, 2.7, 7.4, 8.3, 9.1, 9.7};
        for (size_t index = 0; index < bars_.size(); ++index) {
            const double angle = timestamp * speeds[index] + index * 1.7;
            const double wave = 0.5 + 0.3 * std::sin(angle) + 0.2 * std::sin(angle * 1.7);
            const double height =
                playing_ ? std::max(barWidth, size.height * std::lerp(lows[index], highs[index], wave))
                         : barWidth;
            const double x = barWidth / 2 + index * (size.width - barWidth) / (barCount - 1);
            View::performWithoutAnimation([&] {
                bars_[index]->setFrame({x - barWidth / 2, (size.height - height) / 2, barWidth, height});
            });
        }
        return pending || (playing_ && window());
    }

    private:
    static constexpr size_t barCount = 6;
    static constexpr double barWidth = 2;
    std::array<std::shared_ptr<View>, barCount> bars_;
    bool playing_ = false;
};
} // namespace morphglass::detail::nowPlaying
