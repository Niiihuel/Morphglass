//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

// The system's headers need this one first.
#include <windows.h>
#include <cstddef>
#include <cstdint>
#include <d2d1.h>
#include <vector>
#include <wincodec.h>
#include <wrl/client.h>

namespace typeset::detail {
// A picture in memory that Direct2D draws on with the processor, one of its units for each pixel. It begins
// empty, and it can be made on any thread, which is the one that uses it.
class PixelCanvas {
    public:
    PixelCanvas() = default;

    PixelCanvas(size_t width, size_t height);

    // Null if the system could not make it.
    ID2D1RenderTarget *target() const {
        return board_.target.Get();
    }

    // Ends the drawing. Top-down rows of premultiplied BGRA8, or nothing if it failed.
    std::vector<uint8_t> finish();

    // Null without Direct2D.
    static ID2D1Factory *factory();

    private:
    // What is drawn on. Making one costs more than most drawings, so each thread keeps its last one.
    struct Board {
        UINT width = 0;
        UINT height = 0;
        Microsoft::WRL::ComPtr<IWICBitmap> bitmap;
        Microsoft::WRL::ComPtr<ID2D1RenderTarget> target;
    };

    static Board makeBoard(UINT width, UINT height);

    static thread_local Board spare_;

    UINT width_ = 0;
    UINT height_ = 0;
    Board board_;
};
} // namespace typeset::detail
