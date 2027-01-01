//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Source/Views/Dock/DockLayout.h"
#include "Tests/Support/ComponentScene.h"
#include <iostream>

namespace {
using namespace morphglass::detail::dock;
using morphglass::testing::near;
using morphglass::testing::require;

// The Dock of macOS 27 at a side of the screen, with the pointer at 300 and icons of 96 points under it.
void growsAsApples() {
    const std::vector<double> edges{7.43, 69.51, 148.14, 241.93, 341.9, 437.39, 518.96, 582.74, 642.98};
    const auto items = spans(std::vector<double>(8, 1), 84.24, 56.24, Magnification{300, 96, 1});
    for (size_t index = 0; index < items.size(); ++index) {
        require(near(items[index].start, edges[index], 0.02), "An item is not where Apple's is");
        require(near(items[index].end(), edges[index + 1], 0.02), "An item does not end where Apple's does");
    }
}

void restsAsApples() {
    // Eight pictures of 64 points, the separator and the trash.
    const auto items = spans({1, 1, 1, 1, 1, 1, 1, 1, separatorPlaces, 1}, 190.7, 64);
    require(near(items[1].start, 258.7) && near(items[8].start, 734.7), "The places are not of 68 points");
    require(near(items[8].length, 30.6) && near(items[9].start, 765.3), "The separator is not Apple's");
}

void growsBySteps() {
    const auto rest = spans({1, 1, 1}, 0, 64);
    require(spans({1, 1, 1}, 0, 64, Magnification{100, 128, 0}) == rest, "It grows without an amount");
    require(spans({1, 1, 1}, 0, 64, Magnification{100, 32, 1}) == rest, "A smaller size shrinks the items");
    const auto middle = spans({1, 1, 1}, 0, 64, Magnification{102, 128, 1})[1];
    require(near(middle.length, 132) && near(middle.middle(), 102), "The one under the pointer moves");
}
} // namespace

int main() {
    try {
        growsAsApples();
        restsAsApples();
        growsBySteps();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
