//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Source/Views/Dock/DockLayout.h"
#include "Tests/Support/ComponentScene.h"
#include <array>
#include <iostream>
#include <vector>

namespace {
using namespace morphglass::detail::dock;
using morphglass::testing::near;
using morphglass::testing::require;

// The Dock of macOS 27 at a side of the screen, with the pointer at 300 and icons of 96 points under it.
void growsAsApples() {
    const std::vector<double> edges{7.43, 69.51, 148.14, 241.93, 341.9, 437.39, 518.96, 582.74, 642.98};
    const auto metrics = metricsFor(56.24);
    for (size_t index = 0; index < edges.size(); ++index) {
        const double edge = magnified(84.24 + index * metrics.place(), metrics, Magnification{300, 96, 1});
        require(near(edge, edges[index], 0.02), "An item is not where Apple's is");
    }
}

void measuresAsApples() {
    for (const auto &[size, place, thickness] : std::vector<std::array<double, 3>>{
             {16, 18, 30}, {32, 34, 46}, {48, 52, 68}, {64, 68, 84}, {79.21, 83.21, 99.21}
         }) {
        const auto metrics = metricsFor(size);
        require(near(metrics.place(), place) && near(metrics.thickness(), thickness), "Not Apple's sizes");
    }
}

void fitsTheScreen() {
    require(fittingSize(64, 9.45, 1024) == 64, "A Dock that fits gets smaller");
    require(near(fittingSize(128, 10.45, 1024), 79.21, 0.01), "It is not as large as Apple's on that screen");
    // At a side, under the menu bar.
    require(near(fittingSize(64, 10.45, 738), 56.24, 0.01), "It is not as large as Apple's at a side");
    const double small = fittingSize(64, 30, 1024);
    require(small < 48 && small >= 16, "Many items do not get small");
    const auto metrics = metricsFor(small);
    require(30 * metrics.place() + 2 * metrics.padding <= 1024, "Many items do not fit");
    require(fittingSize(64, 500, 1024) == 16, "There is no smallest size");
}

void growsBySteps() {
    const auto metrics = metricsFor(64);
    const Span rest{68, 68};
    require(magnified(rest, metrics, std::nullopt) == rest, "It grows without a pointer");
    require(magnified(rest, metrics, Magnification{100, 128, 0}) == rest, "It grows without an amount");
    require(magnified(rest, metrics, Magnification{100, 32, 1}) == rest, "A smaller size shrinks the items");
    const auto middle = magnified(rest, metrics, Magnification{102, 128, 1});
    require(near(middle.length, 132) && near(middle.middle(), 102), "The one under the pointer moves");
    // Small pictures have less around them, at any size.
    const auto small = magnified(Span{34, 34}, metricsFor(32), Magnification{51, 128, 1});
    require(near(small.length, 130), "A small one does not grow as Apple's");
}
} // namespace

int main() {
    try {
        growsAsApples();
        measuresAsApples();
        fitsTheScreen();
        growsBySteps();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
