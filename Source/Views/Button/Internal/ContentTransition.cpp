//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Views/Button/Internal/ContentTransition.h"
#include "Source/Images/Internal/PixelImageSource.h"
#include <algorithm>
#include <cmath>

namespace uiui::detail::button {
void ContentTransition::begin(const std::shared_ptr<const Image> &from, std::shared_ptr<const Image> to) {
    clear();
    target_ = std::move(to);
    const auto reference = target_ ? target_ : from;
    if (!reference || from == target_) {
        return;
    }
    pixelSize_ = reference->pixelSize();
    scale_ = reference->scale();
    const size_t width = static_cast<size_t>(pixelSize_.width);
    const size_t height = static_cast<size_t>(pixelSize_.height);
    if (width == 0 || height == 0 || width > 16384 || height > 16384 || width > 16777216 / height) {
        return;
    }
    from_.assign(width * height * 4, 0);
    to_.assign(width * height * 4, 0);
    if ((from && !from->makeContent()->copyPixels(width, height, from_)) ||
        (target_ && !target_->makeContent()->copyPixels(width, height, to_))) {
        from_.clear();
        to_.clear();
    }
}

std::shared_ptr<const Image> ContentTransition::image(double progress) const {
    if (progress >= 1 || from_.empty()) {
        return target_;
    }
    progress = std::clamp(progress, 0.0, 1.0);
    std::vector<uint8_t> pixels(from_.size());
    for (size_t i = 0; i < pixels.size(); ++i) {
        pixels[i] = static_cast<uint8_t>(std::lround(std::lerp(double(from_[i]), double(to_[i]), progress)));
    }
    return Image::fromSource(std::make_shared<PixelImageSource>(pixelSize_, std::move(pixels)), scale_);
}

void ContentTransition::clear() {
    target_.reset();
    from_.clear();
    to_.clear();
}

double feedbackProgress(double fraction) {
    fraction = std::clamp(fraction, 0.0, 1.0);
    if (fraction == 0 || fraction == 1) {
        return fraction;
    }
    // Evaluates the default cubic Bezier timing curve (control points (0.25, 0.1) and (0.25, 1.0)).
    double low = 0;
    double high = 1;
    for (int i = 0; i < 40; ++i) {
        const double t = (low + high) / 2;
        const double inverse = 1 - t;
        const double x = .75 * inverse * inverse * t + .75 * inverse * t * t + t * t * t;
        if (x < fraction) {
            low = t;
        } else {
            high = t;
        }
    }
    const double t = (low + high) / 2;
    const double inverse = 1 - t;
    return .3 * inverse * inverse * t + 3 * inverse * t * t + t * t * t;
}
} // namespace uiui::detail::button
