//
//  Created by ktiays on 2026/11/13.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Colors/Color.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/Control/ControlState.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace morphglass::detail {

// Shared backing model between Slider and its visual element, enforcing range ordering
// and value clamping.
class SliderDataModel {
    public:
    SliderDataModel() = default;

    float value() const {
        return value_;
    }

    float minimumValue() const {
        return minValue_;
    }

    float maximumValue() const {
        return maxValue_;
    }

    bool setValue(float value) {
        return setValue(value, minValue_, maxValue_);
    }

    bool setMinimumValue(float minimumValue) {
        if (minimumValue == minValue_) {
            return false;
        }
        const float nextMax = std::fmax(maxValue_, minimumValue);
        return setValue(value_, minimumValue, nextMax);
    }

    bool setMaximumValue(float maximumValue) {
        if (maximumValue == maxValue_) {
            return false;
        }
        const float nextMin = std::fmin(minValue_, maximumValue);
        return setValue(value_, nextMin, maximumValue);
    }

    double normalizedValue() const {
        return normalized(value_);
    }

    const std::vector<float> &ticks() const {
        return ticks_;
    }

    bool allowsTickValuesOnly() const {
        return allowsTickValuesOnly_ && !ticks_.empty();
    }

    void setTicks(std::vector<float> ticks, bool allowsTickValuesOnly) {
        ticks_ = std::move(ticks);
        std::ranges::sort(ticks_);
        allowsTickValuesOnly_ = allowsTickValuesOnly;
    }

    double normalized(float value) const {
        const float span = maxValue_ - minValue_;
        return span > 0.0f ? static_cast<double>((value - minValue_) / span) : 0.0;
    }

    // Where it stops when it is taken there, both from 0 to 1.
    double stopNear(double part) const {
        if (!allowsTickValuesOnly()) {
            return part;
        }
        return normalized(*std::ranges::min_element(ticks_, {}, [&](float tick) {
            return std::abs(normalized(tick) - part);
        }));
    }

    // The same for a step, which may be shorter than what there is to the next one.
    float stopTowards(float value) const {
        if (!allowsTickValuesOnly()) {
            return value;
        }
        const float nearest =
            *std::ranges::min_element(ticks_, {}, [&](float tick) { return std::abs(tick - value); });
        if (value > value_ && nearest <= value_) {
            const auto next = std::ranges::upper_bound(ticks_, value_);
            return next != ticks_.end() ? *next : value_;
        }
        if (value < value_ && nearest >= value_) {
            const auto next = std::ranges::lower_bound(ticks_, value_);
            return next != ticks_.begin() ? *std::prev(next) : value_;
        }
        return nearest;
    }

    bool isContinuous() const {
        return continuous_;
    }

    void setContinuous(bool continuous) {
        continuous_ = continuous;
    }

    const std::optional<Color> &minimumTrackTintColor() const {
        return minimumTrackTintColor_;
    }

    void setMinimumTrackTintColor(std::optional<Color> color) {
        minimumTrackTintColor_ = std::move(color);
    }

    const std::optional<Color> &maximumTrackTintColor() const {
        return maximumTrackTintColor_;
    }

    void setMaximumTrackTintColor(std::optional<Color> color) {
        maximumTrackTintColor_ = std::move(color);
    }

    const std::optional<Color> &thumbTintColor() const {
        return thumbTintColor_;
    }

    void setThumbTintColor(std::optional<Color> color) {
        thumbTintColor_ = std::move(color);
    }

    const std::shared_ptr<const Image> &minimumValueImage() const {
        return minimumValueImage_;
    }

    void setMinimumValueImage(std::shared_ptr<const Image> image) {
        minimumValueImage_ = std::move(image);
    }

    const std::shared_ptr<const Image> &maximumValueImage() const {
        return maximumValueImage_;
    }

    void setMaximumValueImage(std::shared_ptr<const Image> image) {
        maximumValueImage_ = std::move(image);
    }

    std::shared_ptr<const Image> thumbImage(ControlState state) const {
        const auto key = static_cast<uint64_t>(state);
        if (const auto it = thumbImages_.find(key); it != thumbImages_.end() && it->second) {
            return it->second;
        }
        if (key != 0) {
            if (const auto normal = thumbImages_.find(0); normal != thumbImages_.end()) {
                return normal->second;
            }
        }
        return nullptr;
    }

    void setThumbImage(std::shared_ptr<const Image> image, ControlState state) {
        const auto key = static_cast<uint64_t>(state);
        if (image) {
            thumbImages_[key] = std::move(image);
        } else {
            thumbImages_.erase(key);
        }
    }

    void clearAllThumbImages() {
        thumbImages_.clear();
    }

    bool isThumbEnabled() const {
        return thumbEnabled_;
    }

    void setThumbEnabled(bool enabled) {
        thumbEnabled_ = enabled;
    }

    bool isTrackEnabled() const {
        return trackEnabled_;
    }

    void setTrackEnabled(bool enabled) {
        trackEnabled_ = enabled;
    }

    bool isMinimumTrackVisible() const {
        return minimumTrackVisible_;
    }

    void setMinimumTrackVisible(bool visible) {
        minimumTrackVisible_ = visible;
    }

    float sliderSpeedMultiplier() const {
        return sliderSpeedMultiplier_;
    }

    void setSliderSpeedMultiplier(float multiplier) {
        sliderSpeedMultiplier_ = multiplier;
    }

    bool isEnabled() const {
        return enabled_;
    }

    void setEnabled(bool enabled) {
        enabled_ = enabled;
    }

    private:
    bool setValue(float value, float minValue, float maxValue) {
        const float clamped = std::fmin(maxValue, std::fmax(minValue, value));
        const bool changed = (value_ != clamped) || (minValue_ != minValue) || (maxValue_ != maxValue);
        value_ = clamped;
        minValue_ = minValue;
        maxValue_ = maxValue;
        return changed;
    }

    float value_ = 0.0f;
    float minValue_ = 0.0f;
    float maxValue_ = 1.0f;
    std::vector<float> ticks_;
    bool allowsTickValuesOnly_ = false;
    bool continuous_ = true;
    std::optional<Color> minimumTrackTintColor_;
    std::optional<Color> maximumTrackTintColor_;
    std::optional<Color> thumbTintColor_;
    std::shared_ptr<const Image> minimumValueImage_;
    std::shared_ptr<const Image> maximumValueImage_;
    std::map<uint64_t, std::shared_ptr<const Image>> thumbImages_;
    bool thumbEnabled_ = true;
    bool trackEnabled_ = false;
    bool minimumTrackVisible_ = true;
    float sliderSpeedMultiplier_ = 1.0f;
    bool enabled_ = true;
};

} // namespace morphglass::detail
