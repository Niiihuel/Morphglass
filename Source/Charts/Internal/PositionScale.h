//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Charts/ChartAxis.h"
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace morphglass::detail {
// The number a value counts as: itself, or its seconds.
std::optional<double> amount(const Plottable &value);

// Takes values to places along a side of the plot. Zero is where its domain starts.
class PositionScale {
    public:
    PositionScale() = default;

    static PositionScale categories(std::vector<std::string> names);

    // `areMoments` tells whether its numbers are seconds.
    static PositionScale
    continuous(double lower, double upper, ChartScale::Type type, double parameter, bool areMoments);

    // From where to where it goes, in points.
    void setRange(double start, double end) {
        start_ = start;
        end_ = end;
    }

    bool isCategorical() const {
        return isCategorical_;
    }

    bool areMoments() const {
        return areMoments_;
    }

    const std::vector<std::string> &names() const {
        return names_;
    }

    double lower() const {
        return lower_;
    }

    double upper() const {
        return upper_;
    }

    ChartScale::Type type() const {
        return type_;
    }

    // The width of a category.
    double step() const;

    // The middle of a category.
    std::optional<double> position(const Plottable &value) const;

    double position(double amount) const;

    std::optional<std::pair<double, double>> range(const Plottable &value) const;

    Plottable value(double position) const;

    std::vector<Plottable> domain() const;

    private:
    double transformed(double value) const;

    double restored(double value) const;

    bool isCategorical_ = false;
    bool areMoments_ = false;
    std::vector<std::string> names_;
    double lower_ = 0;
    double upper_ = 1;
    ChartScale::Type type_ = ChartScale::Type::Linear;
    double parameter_ = 1;
    double start_ = 0;
    double end_ = 1;
};
} // namespace morphglass::detail
