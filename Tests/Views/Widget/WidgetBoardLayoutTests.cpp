//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Source/Views/Widget/WidgetBoardLayout.h"
#include "Tests/Support/ComponentScene.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::detail::widget;
using namespace morphglass::testing;
using lightmorph::Rect;

// The desktop of Apple's recording, under its menu bar: a month, a forecast, two of ours and a photo.
const Rect area{16, 46, 992, 706};
const std::vector<Rect> desktop{
    {16, 46, 164, 164}, {196, 46, 164, 164}, {376, 46, 164, 164}, {556, 46, 344, 164}, {16, 226, 344, 164}
};

void goesWhereApplesGoes() {
    const auto lands = [&](Rect frame, double x, double y) {
        const auto result = landing(frame, desktop, area);
        return result && result->isPlace && result->frame.origin.x == x && result->frame.origin.y == y;
    };
    // Over the edge of the screen and a corner of another: to the nearest, however far.
    require(lands({889, 79, 164, 164}, 736, 226), "It does not go beside the others from the edge");
    require(lands({346, 236, 164, 164}, 376, 226), "It does not go to the place that it is near");
    require(lands({376, 46, 164, 164}, 376, 226), "Over another it does not go to a free place");
    // 88 points away it goes to it, and 92 points away it stays.
    require(lands({752, 312, 164, 164}, 736, 226), "It is not drawn from less than half a place");
    const auto far = landing({756, 316, 164, 164}, desktop, area);
    require(far && !far->isPlace && far->frame.origin.y == 316, "It is drawn from farther than Apple's");
}

void keepsInside() {
    const auto edge = landing({2000, 2000, 164, 164}, desktop, area);
    require(edge && !edge->isPlace, "It does not stay free at a corner");
    require(edge->frame.origin.x == 844 && edge->frame.origin.y == 588, "It leaves the screen");
    const auto first = landing({40, 60, 344, 344}, {}, area);
    require(
        first && first->isPlace && first->frame.origin.x == 16, "The first one does not go to the corner"
    );
    const Rect small{0, 0, 200, 200};
    require(!landing({10, 10, 164, 164}, {{0, 0, 164, 164}}, small), "It goes over another in a full area");
}

void findsPlacesForLargerOnes() {
    const auto places = freePlaces({16, 226, 344, 344}, {{16, 46, 164, 164}}, area);
    require(!places.empty() && places.front().origin.y == 226, "A large one does not go under a small one");
    for (const auto &frame : places) {
        require(std::fmod(frame.origin.x - 16, place) == 0, "It is out of line with the grid");
    }
}

// Where the middle of a small one was on a recording, and after how many of the others there was a gap for
// it.
void partsWhereApplesPart() {
    using enum WidgetFamily;
    const auto check = [](const std::vector<WidgetFamily> &others, lightmorph::Point point, size_t index) {
        const auto found = columnIndex(others, {point.x - 664, point.y - 46});
        require(found == index, "At " + std::to_string(point.y) + " it goes after " + std::to_string(found));
    };
    for (const auto &[y, index] :
         {std::pair{160, 0}, {190, 0}, {220, 1}, {370, 1}, {400, 2}, {550, 2}, {580, 3}, {610, 3}}) {
        check({Small, Medium, Small}, {746, double(y)}, size_t(index));
    }
    for (const auto &[y, index] : {std::pair{480, 3}, {390, 3}, {360, 1}, {210, 1}, {180, 3}, {120, 3}}) {
        check({Small, Medium, Small}, {836, double(y)}, size_t(index));
    }
    for (const double x : {766, 846, 966}) {
        check({Medium, Small, Small}, {x, 126}, 0);
    }
}
} // namespace

int main() {
    try {
        partsWhereApplesPart();
        goesWhereApplesGoes();
        keepsInside();
        findsPlacesForLargerOnes();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
