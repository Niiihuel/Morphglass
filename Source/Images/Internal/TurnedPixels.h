//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace morphglass::detail {
// Copies a picture of `width` by `height`, of four bytes a pixel, after so many quarter turns clockwise.
inline void turnPixels(
    const uint8_t *from,
    size_t fromBytesPerRow,
    size_t width,
    size_t height,
    int turns,
    uint8_t *to,
    size_t toBytesPerRow
) {
    const size_t across = turns % 2 ? height : width;
    const size_t down = turns % 2 ? width : height;
    for (size_t y = 0; y < down; ++y) {
        auto *row = to + y * toBytesPerRow;
        if (turns == 0) {
            std::memcpy(row, from + y * fromBytesPerRow, width * 4);
            continue;
        }
        for (size_t x = 0; x < across; ++x) {
            const size_t fromX = turns == 1 ? y : turns == 2 ? width - 1 - x : width - 1 - y;
            const size_t fromY = turns == 1 ? height - 1 - x : turns == 2 ? height - 1 - y : x;
            std::memcpy(row + x * 4, from + fromY * fromBytesPerRow + fromX * 4, 4);
        }
    }
}
} // namespace morphglass::detail
