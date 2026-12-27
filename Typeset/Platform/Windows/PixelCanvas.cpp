//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Typeset/Platform/Windows/PixelCanvas.h"
#include <algorithm>
#include <d2d1helper.h>
#include <utility>

namespace typeset::detail {
namespace {
using Microsoft::WRL::ComPtr;

struct Factories {
    ComPtr<ID2D1Factory> drawing;
    ComPtr<IWICImagingFactory> pictures;

    Factories() {
        // The pictures' factory is a COM object. This serves the threads that did not choose how to use COM,
        // and takes that choice from none.
        CO_MTA_USAGE_COOKIE cookie;
        CoIncrementMTAUsage(&cookie);
        D2D1CreateFactory(D2D1_FACTORY_TYPE_MULTI_THREADED, drawing.GetAddressOf());
        CoCreateInstance(
            CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(pictures.GetAddressOf())
        );
    }
};

// Never destroyed: images and fonts in static storage outlive any order of destruction.
const Factories &factories() {
    static const Factories &shared = *new Factories;
    return shared;
}
} // namespace

thread_local PixelCanvas::Board PixelCanvas::spare_;

PixelCanvas::Board PixelCanvas::makeBoard(UINT width, UINT height) {
    const auto &shared = factories();
    const auto properties = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_SOFTWARE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        96,
        96
    );
    Board board{width, height};
    if (!shared.pictures || !shared.drawing ||
        FAILED(shared.pictures->CreateBitmap(
            width, height, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, board.bitmap.GetAddressOf()
        )) ||
        FAILED(shared.drawing->CreateWicBitmapRenderTarget(
            board.bitmap.Get(), properties, board.target.GetAddressOf()
        ))) {
        return {};
    }
    return board;
}

PixelCanvas::PixelCanvas(size_t width, size_t height)
    : width_(static_cast<UINT>(width)), height_(static_cast<UINT>(height)) {
    if (spare_.target && spare_.width >= width_ && spare_.height >= height_) {
        board_ = std::exchange(spare_, {});
    } else {
        // Those that come next have sizes like this one.
        const auto roomFor = [](UINT length, UINT before) {
            return std::max((length + 255) / 256 * 256, before);
        };
        board_ = makeBoard(roomFor(width_, spare_.width), roomFor(height_, spare_.height));
    }
    if (const auto target = board_.target.Get()) {
        target->BeginDraw();
        target->SetTransform(D2D1::Matrix3x2F::Identity());
        target->PushAxisAlignedClip(
            D2D1::RectF(0, 0, static_cast<FLOAT>(width_), static_cast<FLOAT>(height_)),
            D2D1_ANTIALIAS_MODE_ALIASED
        );
        target->Clear(D2D1::ColorF(0, 0, 0, 0));
    }
}

std::vector<uint8_t> PixelCanvas::finish() {
    constexpr size_t mostKept = 2048 * 1024;
    Board board = std::exchange(board_, {});
    if (!board.target) {
        return {};
    }
    std::vector<uint8_t> pixels(static_cast<size_t>(width_) * height_ * 4);
    board.target->PopAxisAlignedClip();
    const WICRect area{0, 0, static_cast<INT>(width_), static_cast<INT>(height_)};
    if (FAILED(board.target->EndDraw()) ||
        FAILED(
            board.bitmap->CopyPixels(&area, width_ * 4, static_cast<UINT>(pixels.size()), pixels.data())
        )) {
        return {};
    }
    if (static_cast<size_t>(board.width) * board.height <= mostKept) {
        spare_ = std::move(board);
    }
    return pixels;
}

ID2D1Factory *PixelCanvas::factory() {
    return factories().drawing.Get();
}
} // namespace typeset::detail
