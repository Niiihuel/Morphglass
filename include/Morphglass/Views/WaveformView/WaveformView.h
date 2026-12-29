//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Colors/Color.h"
#include "Morphglass/Views/View/View.h"
#include <array>
#include <functional>
#include <memory>
#include <optional>

namespace morphglass {
// Bars that rise and fall while something plays, and rest as dots otherwise. The symbol catalog's waveform is
// a still image.
class WaveformView final : public View {
    public:
    // It is drawn for this size, whatever its frame.
    static constexpr lightmorph::Size size{20, 20};

    static constexpr size_t barCount = 6;

    // How tall each bar is, from 0 to 1 and from the left.
    using Levels = std::array<double, barCount>;

    static std::shared_ptr<WaveformView> create();

    bool isPlaying() const {
        return playing_;
    }

    void setPlaying(bool playing);

    // What is heard, which it asks for each time that it draws while it plays. Without one the bars move on
    // their own.
    void setLevelSource(std::function<Levels()> source);

    // Without one it is white, with the material that glass gives to secondary text.
    void setColor(std::optional<Color> color);

    lightmorph::Size sizeThatFits(lightmorph::Size) const override {
        return size;
    }

    protected:
    void didMoveToWindow() override;

    bool advanceAnimations(double timestamp) override;

    private:
    WaveformView() = default;

    void updateMaterial();

    static constexpr double barWidth = 2;
    std::array<std::shared_ptr<View>, barCount> bars_;
    std::function<Levels()> source_;
    std::optional<Color> color_;
    bool playing_ = false;
    double drawnAt_ = -1;
};
} // namespace morphglass
