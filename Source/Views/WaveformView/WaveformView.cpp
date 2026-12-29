//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/WaveformView/WaveformView.h"
#include <algorithm>
#include <cmath>

namespace morphglass {
std::shared_ptr<WaveformView> WaveformView::create() {
    std::shared_ptr<WaveformView> view(new WaveformView());
    view->setUserInteractionEnabled(false);
    for (auto &bar : view->bars_) {
        bar = std::make_shared<View>();
        bar->setBackgroundColor(Color::white());
        bar->layer()->setCornerRadius(barWidth / 2);
        view->addSubview(bar);
    }
    return view;
}

void WaveformView::setPlaying(bool playing) {
    playing_ = playing;
    drawnAt_ = -1;
    setNeedsAnimationUpdate();
}

void WaveformView::setLevelSource(std::function<Levels()> source) {
    source_ = std::move(source);
    drawnAt_ = -1;
    setNeedsAnimationUpdate();
}

void WaveformView::setColor(std::optional<Color> color) {
    color_ = std::move(color);
    for (const auto &bar : bars_) {
        bar->setBackgroundColor(color_.value_or(Color::white()));
    }
    updateMaterial();
}

void WaveformView::updateMaterial() {
    const auto material = color_ ? std::nullopt : Color::secondaryLabel().resolvedMaterial(traitCollection());
    setContentEffects(material ? std::vector{*material} : std::vector<VibrancyEffect>{});
}

void WaveformView::didMoveToWindow() {
    View::didMoveToWindow();
    updateMaterial();
    setNeedsAnimationUpdate();
}

bool WaveformView::advanceAnimations(double timestamp) {
    const bool pending = View::advanceAnimations(timestamp) || (playing_ && window());
    // It can be there for as long as the music, and so small it looks the same with every frame of the
    // screen.
    constexpr double interval = 1.0 / 30;
    if (playing_ && timestamp >= drawnAt_ && timestamp - drawnAt_ < interval * 0.9) {
        return pending;
    }
    drawnAt_ = timestamp;
    static constexpr std::array<double, barCount> lows{0.05, 0.07, 0.3, 0.12, 0.09, 0.06};
    static constexpr std::array<double, barCount> highs{0.6, 0.55, 0.85, 0.95, 0.76, 0.5};
    static constexpr std::array<double, barCount> speeds{2.3, 2.7, 7.4, 8.3, 9.1, 9.7};
    const Levels heard = playing_ && source_ ? source_() : Levels{};
    for (size_t index = 0; index < bars_.size(); ++index) {
        const double angle = timestamp * speeds[index] + index * 1.7;
        const double wave = 0.5 + 0.3 * std::sin(angle) + 0.2 * std::sin(angle * 1.7);
        const double level = !playing_ ? 0
                             : source_ ? std::clamp(heard[index], 0.0, 1.0)
                                       : std::lerp(lows[index], highs[index], wave);
        const double height = std::max(barWidth, size.height * level);
        const double x = barWidth / 2 + index * (size.width - barWidth) / (barCount - 1);
        View::performWithoutAnimation([&] {
            bars_[index]->setFrame({x - barWidth / 2, (size.height - height) / 2, barWidth, height});
        });
    }
    return pending;
}
} // namespace morphglass
