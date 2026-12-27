//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Colors/Color.h"
#include "Morphglass/Views/Label/Label.h"
#include "Scene/GradientLayer.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace morphglass::detail::nowPlaying {
// A line of text that scrolls in a loop while it does not fit.
class MarqueeLabel final : public View {
    public:
    // The title fades out over this length at both ends, outside its resting place at the leading one.
    static constexpr double fade = 4;

    explicit MarqueeLabel(const Font &font) {
        setUserInteractionEnabled(false);
        setClipsToBounds(true);
        for (auto &label : labels_) {
            label = std::make_shared<Label>();
            label->setFont(font);
            label->setTextColor(Color::label());
        }
        fade_->setStartPoint({0, 0.5});
        fade_->setEndPoint({1, 0.5});
        fade_->setColors({{0, 0, 0, 0}, {0, 0, 0, 1}, {0, 0, 0, 1}, {0, 0, 0, 0}});
        layer()->setMask(fade_);
    }

    void install() {
        for (const auto &label : labels_) {
            addSubview(label);
        }
    }

    const Font &font() const {
        return labels_[0]->font();
    }

    // What it needs to show all of the text at once.
    double fittingWidth() const {
        return std::ceil(labels_[0]->intrinsicContentSize().width) + 2 * fade;
    }

    std::string text() const {
        return labels_[0]->text();
    }

    void setText(const std::string &text) {
        if (text == labels_[0]->text()) {
            return;
        }
        for (const auto &label : labels_) {
            label->setText(text);
        }
        start_.reset();
        setNeedsLayout();
    }

    protected:
    void didMoveToWindow() override {
        View::didMoveToWindow();
        start_.reset();
        setNeedsAnimationUpdate();
    }

    void layoutSubviews() override {
        const auto size = bounds().size;
        fade_->setFrame({0, 0, size.width, size.height});
        const double share = std::min(0.5, fade / size.width);
        fade_->setLocations(std::vector<double>{0, share, 1 - share, 1});
        textWidth_ = std::ceil(labels_[0]->intrinsicContentSize().width);
        // The next copy would show beside a title that leaves room for it.
        labels_[1]->setHidden(!scrolls());
        place(0);
        setNeedsAnimationUpdate();
    }

    bool advanceAnimations(double timestamp) override {
        const bool pending = View::advanceAnimations(timestamp);
        if (!window() || !scrolls()) {
            return pending;
        }
        const double elapsed = timestamp - start_.value_or(timestamp);
        start_ = timestamp - elapsed;
        const double cycle = delay + (textWidth_ + gap) / speed;
        place(std::max(0.0, std::fmod(elapsed, cycle) - delay) * speed);
        return true;
    }

    private:
    // A title that does not fit rests, then scrolls until its next copy takes its place.
    static constexpr double delay = 3;
    static constexpr double speed = 30;
    static constexpr double gap = 40;

    bool scrolls() const {
        return textWidth_ > bounds().size.width - 2 * fade;
    }

    void place(double offset) {
        View::performWithoutAnimation([&] {
            const double height = bounds().size.height;
            const double x = fade - offset;
            labels_[0]->setFrame({x, 0, textWidth_, height});
            labels_[1]->setFrame({x + textWidth_ + gap, 0, textWidth_, height});
        });
    }

    std::array<std::shared_ptr<Label>, 2> labels_;
    std::shared_ptr<lightmorph::GradientLayer> fade_ = std::make_shared<lightmorph::GradientLayer>();
    double textWidth_ = 0;
    std::optional<double> start_;
};
} // namespace morphglass::detail::nowPlaying
